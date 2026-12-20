#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <pthread.h>
#include <string.h>
#include <stdint.h>

typedef struct Block {
    void *ptr;
    size_t size;
    void *caller;
    int freed;
    struct Block *next;
} Block;

static Block *head = NULL;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int inside_hook = 0;

static size_t total_allocated = 0;
static size_t total_freed = 0;
static size_t current_usage = 0;
static size_t peak_usage = 0;
static size_t malloc_calls = 0;
static size_t calloc_calls = 0;
static size_t realloc_calls = 0;
static size_t free_calls = 0;
static size_t double_frees = 0;

static void *(*real_malloc)(size_t) = NULL;
static void *(*real_calloc)(size_t, size_t) = NULL;
static void *(*real_realloc)(void *, size_t) = NULL;
static void (*real_free)(void *) = NULL;

static void init_hooks() {
    if (!real_malloc) {
        real_malloc = dlsym(RTLD_NEXT, "malloc");
        real_calloc = dlsym(RTLD_NEXT, "calloc");
        real_realloc = dlsym(RTLD_NEXT, "realloc");
        real_free = dlsym(RTLD_NEXT, "free");
    }
}

static void record_alloc(void *ptr, size_t size, void *caller) {
    if (!ptr) return;
    pthread_mutex_lock(&lock);
    Block *b = (Block *)real_malloc(sizeof(Block));
    b->ptr = ptr;
    b->size = size;
    b->caller = caller;
    b->freed = 0;
    b->next = head;
    head = b;

    total_allocated += size;
    current_usage += size;
    if (current_usage > peak_usage) peak_usage = current_usage;
    pthread_mutex_unlock(&lock);
}

void *malloc(size_t size) {
    init_hooks();
    void *ptr = real_malloc(size);
    if (!inside_hook) {
        inside_hook = 1;
        pthread_mutex_lock(&lock);
        malloc_calls++;
        pthread_mutex_unlock(&lock);
        record_alloc(ptr, size, __builtin_return_address(0));
        inside_hook = 0;
    }
    return ptr;
}

void *calloc(size_t nmemb, size_t size) {
    if (!real_calloc) {
        static char static_buf[4096];
        return static_buf;
    }
    void *ptr = real_calloc(nmemb, size);
    if (!inside_hook) {
        inside_hook = 1;
        pthread_mutex_lock(&lock);
        calloc_calls++;
        pthread_mutex_unlock(&lock);
        record_alloc(ptr, nmemb * size, __builtin_return_address(0));
        inside_hook = 0;
    }
    return ptr;
}

void *realloc(void *ptr, size_t size) {
    init_hooks();
    if (!ptr) return malloc(size);
    void *new_ptr = real_realloc(ptr, size);
    if (!inside_hook && new_ptr) {
        inside_hook = 1;
        pthread_mutex_lock(&lock);
        realloc_calls++;
        Block *curr = head;
        while (curr) {
            if (curr->ptr == ptr && !curr->freed) {
                total_freed += curr->size;
                current_usage -= curr->size;
                curr->freed = 1;
                break;
            }
            curr = curr->next;
        }
        pthread_mutex_unlock(&lock);
        record_alloc(new_ptr, size, __builtin_return_address(0));
        inside_hook = 0;
    }
    return new_ptr;
}

void free(void *ptr) {
    if (!ptr) return;
    init_hooks();
    if (inside_hook) {
        real_free(ptr);
        return;
    }
    inside_hook = 1;
    pthread_mutex_lock(&lock);
    free_calls++;
    Block *curr = head;
    int found_active = 0;
    int found_freed = 0;

    while (curr) {
        if (curr->ptr == ptr) {
            if (!curr->freed) {
                curr->freed = 1;
                total_freed += curr->size;
                current_usage -= curr->size;
                found_active = 1;
            } else {
                found_freed = 1;
            }
            break;
        }
        curr = curr->next;
    }

    if (found_active) {
        pthread_mutex_unlock(&lock);
        real_free(ptr);
    } else if (found_freed) {
        double_frees++;
        fprintf(stderr, "[ALERT] Double-Free detected and prevented at address %p!\n", ptr);
        pthread_mutex_unlock(&lock);
    } else {
        pthread_mutex_unlock(&lock);
        real_free(ptr);
    }
    inside_hook = 0;
}

__attribute__((destructor))
static void generate_report() {
    inside_hook = 1;
    FILE *f = fopen("report.json", "w");
    if (!f) return;

    size_t leaked_bytes = 0;
    Block *curr = head;
    while (curr) {
        if (!curr->freed) leaked_bytes += curr->size;
        curr = curr->next;
    }

    fprintf(f, "{\n");
    fprintf(f, "  \"total_allocated\": %zu,\n", total_allocated);
    fprintf(f, "  \"total_freed\": %zu,\n", total_freed);
    fprintf(f, "  \"leaked_bytes\": %zu,\n", leaked_bytes);
    fprintf(f, "  \"peak_usage\": %zu,\n", peak_usage);
    fprintf(f, "  \"malloc_calls\": %zu,\n", malloc_calls);
    fprintf(f, "  \"calloc_calls\": %zu,\n", calloc_calls);
    fprintf(f, "  \"realloc_calls\": %zu,\n", realloc_calls);
    fprintf(f, "  \"free_calls\": %zu,\n", free_calls);
    fprintf(f, "  \"double_frees\": %zu,\n", double_frees);
    fprintf(f, "  \"leaks\": [\n");

    curr = head;
    int first = 1;
    while (curr) {
        if (!curr->freed) {
            Dl_info info;
            uintptr_t offset = 0;
            const char *fname = "";
            if (dladdr(curr->caller, &info) && info.dli_fname) {
                fname = info.dli_fname;
                offset = ((uintptr_t)info.dli_fbase == 0x400000)
                    ? (uintptr_t)curr->caller
                    : ((uintptr_t)curr->caller - (uintptr_t)info.dli_fbase);
            }
            if (!first) fprintf(f, ",\n");
            fprintf(f, "    {\"address\": \"%p\", \"size\": %zu, \"caller\": \"%p\", \"offset\": \"0x%lx\", \"binary\": \"%s\"}",
                    curr->ptr, curr->size, curr->caller, offset, fname);
            first = 0;
        }
        curr = curr->next;
    }

    fprintf(f, "\n  ]\n}\n");
    fclose(f);
}
