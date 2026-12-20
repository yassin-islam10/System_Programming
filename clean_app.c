#include <stdio.h>
#include <stdlib.h>

int main() {
    int *data = (int *)malloc(50 * sizeof(int));
    for (int i = 0; i < 50; i++) data[i] = i;
    free(data);
    printf("All 200 bytes allocated and properly freed!\n");
    return 0;
}
