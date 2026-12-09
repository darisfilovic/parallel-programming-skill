/* A small program with one obvious hot spot, for finding it with Callgrind.
 *
 * setup() is cheap, smooth() is a 1D three-point stencil applied many times and takes nearly
 * all instructions, checksum() is cheap. The functions are marked noinline: at -O2 the
 * compiler would otherwise inline them into main(), and the profile would charge all the
 * cost to main(). In real code, profile the optimized build with -g and read the per-line
 * annotation instead of forcing noinline everywhere.
 *
 * Usage: hotspot STEPS   (1 to 100000)
 * Exit status: 0 success, 2 bad argument, 3 out of memory. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#define N 4096
#define NOINLINE __attribute__((noinline))

NOINLINE static void setup(double *u, long n) {
    for (long i = 0; i < n; i++) u[i] = (i == n / 2) ? 1.0 : 0.0;
}

NOINLINE static void smooth(double *restrict out, const double *restrict in, long n) {
    out[0] = in[0];
    out[n - 1] = in[n - 1];
    for (long i = 1; i < n - 1; i++) out[i] = 0.25 * in[i - 1] + 0.5 * in[i] + 0.25 * in[i + 1];
}

NOINLINE static double checksum(const double *u, long n) {
    double s = 0.0;
    for (long i = 0; i < n; i++) s += u[i];
    return s;
}

int main(int argc, char **argv) {
    char *end = NULL;
    errno = 0;
    long steps = argc == 2 ? strtol(argv[1], &end, 10) : 0;
    if (argc != 2 || errno != 0 || end == argv[1] || *end != '\0' || steps < 1 ||
        steps > 100000) {
        fprintf(stderr, "usage: %s STEPS  (1 to 100000)\n", argv[0]);
        return 2;
    }
    double *a = malloc(N * sizeof *a), *b = malloc(N * sizeof *b);
    if (!a || !b) {
        fprintf(stderr, "allocation failed\n");
        free(a), free(b);
        return 3;
    }
    setup(a, N);
    for (long s = 0; s < steps; s++) {
        smooth(b, a, N);
        double *t = a;
        a = b;
        b = t;
    }
    /* The stencil weights sum to 1 and the boundary values stay 0, so the total stays 1
     * while the pulse is far from the edges (steps well below N/2 squared). */
    printf("sum %.12f\n", checksum(a, N));
    free(a), free(b);
    return 0;
}
