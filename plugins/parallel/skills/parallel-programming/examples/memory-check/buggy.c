/* Deliberately broken: out-of-bounds write and read, uninitialized values, unchecked
 * malloc, leak. Adapted from the book's companion code (Apache-2.0, see NOTICE).
 * The test target expects Valgrind and AddressSanitizer to reject it. */
#include <stdlib.h>

int main(int argc, char *argv[]) {
    int ipos, ival;
    int *iarray = (int *)malloc(10 * sizeof(int));
    if (argc == 2) ival = atoi(argv[1]);
    for (int i = 0; i <= 10; i++) iarray[i] = ipos;
    for (int i = 0; i <= 10; i++) {
        if (ival == iarray[i]) ipos = i;
    }
    return 0;
}
