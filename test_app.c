#include <stdio.h>
#include <stdlib.h>

void leak_in_helper() {
    int *leaked_array = (int *)malloc(25 * sizeof(int)); // Line 5: 100 Bytes Leak
    leaked_array[0] = 99;
}

int main() {
    // 1. Valid malloc + free
    char *temp = (char *)malloc(64);
    free(temp);

    // 2. calloc + realloc + free
    int *nums = (int *)calloc(10, sizeof(int));
    nums = (int *)realloc(nums, 80);
    free(nums);

    // 3. Intentional Leak (shows function name & exact line number)
    leak_in_helper();

    // 4. Double-Free detection & prevention
    void *ptr = malloc(32);
    free(ptr);
    free(ptr);

    return 0;
}
