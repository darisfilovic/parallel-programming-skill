/* Time an OpenMP loop correctly: wall clock, warm-up, repeats, minimum and median.
 * clock() is shown next to it because it sums CPU time over all threads and so grows
 * with the thread count even when the loop finishes sooner. */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 20000000L
#define REPS 7

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double kernel(const double *a) {
    double s = 0.0;
#pragma omp parallel for reduction(+ : s)
    for (long i = 0; i < N; i++) s += a[i];
    return s;
}

int main(void) {
    double *a = malloc(N * sizeof *a);
    if (!a) {
        fprintf(stderr, "allocation failed\n");
        return 1;
    }
#pragma omp parallel for
    for (long i = 0; i < N; i++) a[i] = 1.0 / (double)(i + 1);

    double serial = 0.0;
    for (long i = 0; i < N; i++) serial += a[i];

    double s = kernel(a); /* warm-up: page faults, thread pool start-up */
    double wall[REPS];
    clock_t c0 = clock();
    for (int r = 0; r < REPS; r++) {
        double t0 = omp_get_wtime();
        s = kernel(a);
        wall[r] = omp_get_wtime() - t0;
    }
    double cpu = (double)(clock() - c0) / CLOCKS_PER_SEC / REPS;
    qsort(wall, REPS, sizeof wall[0], cmp_double);

    printf("threads %d  wall min %.4f s  median %.4f s  clock() per rep %.4f s\n",
           omp_get_max_threads(), wall[0], wall[REPS / 2], cpu);
    /* The parallel sum adds in a different order, so compare with a tolerance. */
    double rel = (s - serial) / serial;
    if (rel < -1e-12 || rel > 1e-12) {
        fprintf(stderr, "sum mismatch: %.17g vs %.17g\n", s, serial);
        free(a);
        return 1;
    }
    free(a);
    return 0;
}
