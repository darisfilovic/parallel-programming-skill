/* Cache conflict misses from a power-of-two leading dimension.
 *
 * Sums every column of an n x n row-major matrix three ways:
 *   column order, ld = n        inner loop strides by n doubles
 *   column order, ld = n + 8    the same, with each row padded by one cache line
 *   row order,    ld = n        loops interchanged, contiguous access
 * With n = 4096 the stride is 32 KiB. Addresses that differ by a multiple of (cache size /
 * associativity), 4 KiB for a 32 KiB 8-way L1, map to the same cache set, so the rows touched by
 * one column fight over a few ways and the lines are evicted before the next column reuses them.
 * Padding spreads the rows over all sets; interchanging the loops avoids the stride altogether.
 *
 * Measured on a desktop x86 CPU (gcc -O2, n = 4096): about 150 ms per sweep unpadded, 16 ms
 * padded and a few ms in row order. Timings are printed, not checked: they depend on the cache.
 *
 * Usage: conflict [N] [REPEATS]  (defaults 4096 and 3). Exit 0 ok, 1 the three column sums
 * differ, 2 bad arguments or allocation failure. */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PAD 8 /* doubles: one 64-byte cache line */

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

static void column_order(const double *a, size_t n, size_t ld, double *colsum)
{
    for (size_t j = 0; j < n; j++) {
        double s = 0.0;
        for (size_t i = 0; i < n; i++)
            s += a[i * ld + j];
        colsum[j] = s;
    }
}

static void row_order(const double *a, size_t n, size_t ld, double *colsum)
{
    for (size_t j = 0; j < n; j++)
        colsum[j] = 0.0;
    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < n; j++)
            colsum[j] += a[i * ld + j];
}

static int parse_size(const char *s, size_t *out)
{
    if (s == NULL || *s < '0' || *s > '9')
        return -1;
    char *end;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > SIZE_MAX)
        return -1;
    *out = (size_t)v;
    return 0;
}

/* Fills an n x n matrix stored with leading dimension ld; the padding stays untouched. */
static void fill(double *a, size_t n, size_t ld)
{
    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < n; j++)
            a[i * ld + j] = (double)((i * 7 + j * 3) % 16);
}

typedef void (*kernel)(const double *, size_t, size_t, double *);

static double time_kernel(kernel k, const double *a, size_t n, size_t ld, double *colsum,
                          size_t reps)
{
    double best = INFINITY;
    for (size_t r = 0; r < reps; r++) {
        double t = now();
        k(a, n, ld, colsum);
        best = fmin(best, now() - t);
    }
    return best;
}

int main(int argc, char *argv[])
{
    size_t n = 4096, reps = 3;
    if (argc > 3 || (argc > 1 && parse_size(argv[1], &n) != 0) ||
        (argc > 2 && parse_size(argv[2], &reps) != 0) || n == 0 || n > 16384 || reps == 0 ||
        reps > 100) {
        fprintf(stderr, "usage: %s [N 1..16384] [REPEATS 1..100]\n", argv[0]);
        return 2;
    }
    size_t ldp = n + PAD;
    double *a = malloc(n * n * sizeof *a);        /* n <= 16384: at most 2 GiB, no overflow */
    double *ap = malloc(n * ldp * sizeof *ap);
    double *s1 = malloc(n * sizeof *s1), *s2 = malloc(n * sizeof *s2);
    double *s3 = malloc(n * sizeof *s3);
    int rc = 2;
    if (a == NULL || ap == NULL || s1 == NULL || s2 == NULL || s3 == NULL) {
        fprintf(stderr, "allocation failed for N = %zu\n", n);
        goto out;
    }
    fill(a, n, n);
    fill(ap, n, ldp);
#ifdef CONFLICT_BREAK
    ap[ldp * (n - 1)] += 1.0; /* test-only broken build: one element differs */
#endif

    double t1 = time_kernel(column_order, a, n, n, s1, reps);
    double t2 = time_kernel(column_order, ap, n, ldp, s2, reps);
    double t3 = time_kernel(row_order, a, n, n, s3, reps);
    printf("n %zu, stride %zu bytes, min of %zu runs\n", n, n * sizeof(double), reps);
    printf("column order, ld %zu: %.3f ms\n", n, 1e3 * t1);
    printf("column order, ld %zu: %.3f ms (%.1fx faster)\n", ldp, 1e3 * t2, t1 / t2);
    printf("row order,    ld %zu: %.3f ms (%.1fx faster)\n", n, 1e3 * t3, t1 / t3);

    /* Small integers: every sum is exact, so the three results must match bit for bit. */
    if (memcmp(s1, s2, n * sizeof *s1) != 0 || memcmp(s1, s3, n * sizeof *s1) != 0) {
        fprintf(stderr, "FAIL: column sums differ between the three versions\n");
        rc = 1;
        goto out;
    }
    puts("ok: all three versions give the same column sums");
    rc = 0;
out:
    free(a);
    free(ap);
    free(s1);
    free(s2);
    free(s3);
    return rc;
}
