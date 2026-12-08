/* The corrected version of buggy.c: values initialized, loops in bounds, malloc checked,
 * memory freed. Valgrind and AddressSanitizer must report nothing. */
#include <stdio.h>
#include <stdlib.h>

#define LEN 10

int main(int argc, char *argv[]) {
    int ival = (argc == 2) ? atoi(argv[1]) : 0;
    int ipos = -1;
    int *iarray = malloc(LEN * sizeof *iarray);
    if (!iarray) {
        fprintf(stderr, "allocation failed\n");
        return 1;
    }
    for (int i = 0; i < LEN; i++) iarray[i] = i;
    for (int i = 0; i < LEN; i++) {
        if (ival == iarray[i]) ipos = i;
    }
    printf("position %d\n", ipos);
    free(iarray);
    return 0;
}
