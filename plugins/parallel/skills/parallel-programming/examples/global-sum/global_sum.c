/* Global sums on one node: accuracy, cost, and a result that does not depend on the thread count.
 *
 * Prints relative error and time for the plain, long double, pairwise, Kahan, Neumaier and
 * vectorizable two-sum (dd) loops on data that spans nine orders of magnitude, then two OpenMP
 * sums:
 *   reduction     omp reduction(+): fast, last digits change with the thread count
 *   fixed blocks  one partial sum per block of BLOCK elements, combined serially in block order;
 *                 the blocks do not depend on the threads, so the result is bitwise identical
 *
 * The bits are also printed for data that nearly cancels, where a dd sum over two halves differs
 * from one over the whole array but the fixed blocks do not. The errors are checked, the times
 * are only printed.
 *
 * Usage: global_sum [N]  (default 2^24). Exit 0 ok, 1 a check failed, 2 bad arguments,
 * 3 allocation or clock failure. */
#include "sums.h"

#include <errno.h>
#include <float.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define BLOCK ((size_t)4096)
#define MAX_N ((size_t)1 << 30)
#define REPS 5

/* Seconds on the monotonic clock, or NAN if the clock cannot be read. */
static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return NAN;
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* Test builds (-DSUM_TESTING) make the k-th malloc fail when SUM_FAIL_ALLOC=k. */
static void *xmalloc(size_t bytes)
{
#ifdef SUM_TESTING
    static long calls = 0, fail_at = -1;
    if (fail_at < 0) {
        const char *e = getenv("SUM_FAIL_ALLOC");
        fail_at = e != NULL ? strtol(e, NULL, 10) : 0;
    }
    if (++calls == fail_at)
        return NULL;
#endif
    return malloc(bytes);
}

static double sum_omp(const double *x, size_t n)
{
    double s = 0.0;
#pragma omp parallel for default(none) shared(x, n) reduction(+ : s) schedule(static)
    for (size_t i = 0; i < n; i++)
        s += x[i];
    return s;
}

/* Bitwise identical for any thread count. part has room for (n + BLOCK - 1) / BLOCK values. */
static double sum_blocks_omp(const double *x, size_t n, dd *part)
{
    size_t nb = (n + BLOCK - 1) / BLOCK;
#pragma omp parallel for default(none) shared(x, n, nb, part) schedule(static)
    for (size_t b = 0; b < nb; b++) {
        size_t lo = b * BLOCK, len = n - lo < BLOCK ? n - lo : BLOCK;
        part[b] = sum_dd(x + lo, len);
    }
    dd s = {0.0, 0.0};
    for (size_t b = 0; b < nb; b++)
        s = dd_add(s, part[b]);
    return s.hi;
}

static double sum_two_sum(const double *x, size_t n)
{
    return sum_dd(x, n).hi;
}

typedef double (*kernel)(const double *, size_t);

/* Runs the kernel, prints a line, and fails if the error exceeds limit. */
static int run(const char *name, kernel f, const double *x, size_t n, dd exact, double limit)
{
    /* The volatile pointer keeps the compiler from hoisting a pure kernel out of the timed loop
     * (clang reported 0.000 ms without it). */
    kernel volatile fv = f;
    double best = INFINITY, s = 0.0;
    for (int r = 0; r < REPS; r++) {
        double t = now();
        s = fv(x, n);
        double dt = now() - t;
        if (!(dt >= 0.0)) {
            fprintf(stderr, "clock_gettime failed\n");
            return 3;
        }
        best = fmin(best, dt);
    }
    double e = rel_error(s, exact);
    printf("%-12s error %9.2e  %8.3f ms\n", name, e, 1e3 * best);
    if (!(fabs(e) <= limit)) { /* also true for NaN */
        fprintf(stderr, "FAIL: %s error %.2e exceeds %.2e\n", name, e, limit);
        return 1;
    }
    return 0;
}

static int parse_size(const char *s, size_t *out)
{
    if (*s < '0' || *s > '9')
        return -1;
    char *end;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > SIZE_MAX)
        return -1;
    *out = (size_t)v;
    return 0;
}

int main(int argc, char *argv[])
{
    size_t n = (size_t)1 << 24;
    if (argc > 2 || (argc > 1 && parse_size(argv[1], &n) != 0) || n == 0 || n > MAX_N) {
        fprintf(stderr, "usage: %s [N 1..%zu]\n", argv[0], MAX_N);
        return 2;
    }
    double *x = xmalloc(n * sizeof *x); /* n <= 2^30: no overflow */
    dd *part = xmalloc((n + BLOCK - 1) / BLOCK * sizeof *part);
    int rc = 3;
    if (x == NULL || part == NULL) {
        fprintf(stderr, "allocation failed for N = %zu\n", n);
        goto out;
    }
#pragma omp parallel for default(none) shared(x, n) schedule(static)
    for (size_t i = 0; i < n; i++)
        x[i] = leblanc(i, n);

    /* Limits: n * 2^-53 for sums of n terms, a few 2^-53 for the others. */
    const double u = 0x1p-53, worst = (double)n * u, tight = 2.0 * u;
    dd exact = leblanc_exact(n);
    int threads = 0;
#pragma omp parallel default(none) shared(threads)
#pragma omp single
    threads = omp_get_num_threads();
    printf("threads %d\n", threads);
    printf("n %zu, exact sum %.17g, min of %d runs\n", n, exact.hi, REPS);
    if ((rc = run("plain", sum_plain, x, n, exact, worst)) != 0 ||
        (rc = run("long double", sum_long_double, x, n, exact,
                  (double)n * (0.5 * (double)LDBL_EPSILON) + tight)) != 0 ||
        (rc = run("pairwise", sum_pairwise, x, n, exact, (128.0 + log2((double)n)) * u)) != 0 ||
        (rc = run("Kahan", sum_kahan, x, n, exact, tight)) != 0 ||
        (rc = run("Neumaier", sum_neumaier, x, n, exact, tight)) != 0 ||
        (rc = run("two-sum x8", sum_two_sum, x, n, exact, tight)) != 0 ||
        (rc = run("omp plain", sum_omp, x, n, exact, worst)) != 0)
        goto out;

    rc = 3;
    double t = now(), s = sum_blocks_omp(x, n, part), dt = now() - t;
    if (!(dt >= 0.0)) {
        fprintf(stderr, "clock_gettime failed\n");
        goto out;
    }
#ifdef SUM_BREAK
    s *= 1.0 + 0x1p-50; /* test-only broken build */
#endif
    double e = rel_error(s, exact);
    printf("%-12s error %9.2e  %8.3f ms\n", "omp blocks", e, 1e3 * dt);
    /* Hexadecimal floats show every bit, so runs can be compared as text. */
    printf("omp plain  bits %a\n", sum_omp(x, n));
    printf("omp blocks bits %a\n", s);

    /* Neumaier, not Kahan, survives a term larger than the running sum. */
    const double big[4] = {1.0, 1e100, 1.0, -1e100};
    /* The same terms with one per lane: big has only 4 terms and never enters the lanes. */
    const double lanes[8] = {1.0, 1e100, 1.0, -1e100};
    printf("1 + 1e100 + 1 - 1e100: plain %g, Kahan %g, Neumaier %g, two-sum %g\n",
           sum_plain(big, 4), sum_kahan(big, 4), sum_neumaier(big, 4), sum_dd(big, 4).hi);
    rc = 1;
    if (!(fabs(e) <= tight) || sum_neumaier(big, 4) != 2.0 || sum_dd(big, 4).hi != 2.0 ||
        sum_dd(lanes, 8).hi != 2.0) {
        fprintf(stderr, "FAIL: compensated sum is wrong\n");
        goto out;
    }
    /* Infinities and overflow must come out as in the plain sum, not as NaN. */
    const double inf[10] = {1.0, INFINITY, 2.0}, over[10] = {1e308, 1e308, 1.0};
    const double *bad[2] = {inf, over};
    for (int k = 0; k < 2; k++)
        for (size_t len = 3; len <= 10; len += 7) /* 10: through the lanes, 3: remainder only */
            if (!isinf(sum_kahan(bad[k], len)) || !isinf(sum_neumaier(bad[k], len)) ||
                !isinf(sum_dd(bad[k], len).hi) || !isinf(sum_blocks_omp(bad[k], len, part))) {
                fprintf(stderr, "FAIL: an infinite sum did not stay infinite\n");
                goto out;
            }

    for (size_t i = 0; i < n; i++)
        x[i] = cancelling(i, n);
    dd halves = dd_add(sum_dd(x, n / 2), sum_dd(x + n / 2, n - n / 2));
    printf("cancelling, dd whole   bits %a\n", sum_dd(x, n).hi);
    printf("cancelling, dd halves  bits %a\n", halves.hi);
    printf("cancelling, omp blocks bits %a\n", sum_blocks_omp(x, n, part));
    rc = 0;
out:
    free(x);
    free(part);
    return rc;
}
