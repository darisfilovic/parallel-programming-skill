/* Prefix sums (scans) with OpenMP and their main use: parallel writes to computed offsets.
 *
 *   serial      the reference
 *   omp scan    OpenMP 5.0 directive: reduction(inscan, +: s) with "#pragma omp scan"
 *   two pass    each thread sums its part, an exclusive scan of the part sums gives the starting
 *               offsets, then each thread scans its part from its offset. About 2n additions, so
 *               the speedup limit is p/2, or less when memory bandwidth is the limit.
 *   filter      order-preserving filter: count per thread, exclusive scan, write
 *
 * Integers, so every version must match the reference exactly.
 *
 * Usage: scan [N]  (default 2^24). Exit 0 ok, 1 results differ, 2 bad arguments, 3 allocation or
 * clock failure. */
#include <errno.h>
#include <math.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_N ((size_t)1 << 28)

static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return NAN;
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* Test builds (-DSCAN_TESTING) make the k-th malloc fail when SCAN_FAIL_ALLOC=k. */
static void *xmalloc(size_t bytes)
{
#ifdef SCAN_TESTING
    static long calls = 0, fail_at = -1;
    if (fail_at < 0) {
        const char *e = getenv("SCAN_FAIL_ALLOC");
        fail_at = e != NULL ? strtol(e, NULL, 10) : 0;
    }
    if (++calls == fail_at)
        return NULL;
#endif
    return malloc(bytes);
}

/* Test builds sleep here, so a thread that does not wait for the offsets reads them too early. */
static void test_delay(void)
{
#ifdef SCAN_TESTING
    nanosleep(&(struct timespec){.tv_nsec = 20000000}, NULL);
#endif
}

/* Exclusive: y[i] = x[0] + ... + x[i-1], y[0] = 0. */
static void scan_serial(const int64_t *restrict x, int64_t *restrict y, size_t n)
{
    int64_t s = 0;
    for (size_t i = 0; i < n; i++) {
        y[i] = s;
        s += x[i];
    }
}

static void scan_omp(const int64_t *restrict x, int64_t *restrict y, size_t n)
{
    int64_t s = 0;
    /* Exclusive scan: use s before the directive, update it after. For an inclusive scan swap
     * the two statements and write "scan inclusive(s)". */
#pragma omp parallel for default(none) shared(x, y, n) reduction(inscan, + : s)
    for (size_t i = 0; i < n; i++) {
        y[i] = s;
#pragma omp scan exclusive(s)
        s += x[i];
    }
}

/* Thread t of p owns [n*t/p, n*(t+1)/p). Both passes must use the same split. */
static size_t split(size_t n, int t, int p)
{
    return n * (size_t)t / (size_t)p;
}

/* offset has room for omp_get_max_threads() + 1 values. */
static void scan_two_pass(const int64_t *restrict x, int64_t *restrict y, size_t n,
                          int64_t *restrict offset)
{
    offset[0] = 0;
#pragma omp parallel default(none) shared(x, y, n, offset)
    {
        int t = omp_get_thread_num(), p = omp_get_num_threads();
        size_t lo = split(n, t, p), hi = split(n, t + 1, p);
        int64_t s = 0;
        for (size_t i = lo; i < hi; i++)
            s += x[i];
        offset[t + 1] = s; /* one write per thread: false sharing does not matter here */
#pragma omp barrier
#pragma omp single
        {
            test_delay();
            for (int k = 0; k < p; k++)
                offset[k + 1] += offset[k];
        }
        /* the implicit barrier of single publishes the offsets */
        s = offset[t];
        for (size_t i = lo; i < hi; i++) {
            y[i] = s;
            s += x[i];
        }
    }
}

static int keep(int64_t v)
{
    return v % 3 == 0;
}

/* Copies the kept elements in their original order; returns how many. */
static size_t filter(const int64_t *restrict x, int64_t *restrict out, size_t n,
                     int64_t *restrict offset)
{
    int team = 1;
    offset[0] = 0;
#pragma omp parallel default(none) shared(x, out, n, offset, team)
    {
        int t = omp_get_thread_num(), p = omp_get_num_threads();
        size_t lo = split(n, t, p), hi = split(n, t + 1, p);
        int64_t m = 0;
        for (size_t i = lo; i < hi; i++)
            m += keep(x[i]);
        offset[t + 1] = m;
#pragma omp barrier
#pragma omp single
        {
            test_delay();
            team = p;
            for (int k = 0; k < p; k++)
                offset[k + 1] += offset[k];
        }
        int64_t w = offset[t];
        for (size_t i = lo; i < hi; i++)
            if (keep(x[i]))
                out[w++] = x[i];
    }
    return (size_t)offset[team];
}

static int check(const char *name, double t, const int64_t *a, const int64_t *b, size_t n)
{
    if (!(t >= 0.0)) { /* also true for NaN */
        fprintf(stderr, "clock_gettime failed\n");
        return 3;
    }
    printf("%-9s %8.3f ms\n", name, 1e3 * t);
    if (memcmp(a, b, n * sizeof *a) != 0) {
        fprintf(stderr, "FAIL: %s differs from the serial result\n", name);
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    size_t n = (size_t)1 << 24;
    if (argc > 1) {
        char *end;
        errno = 0;
        unsigned long long v = strtoull(argv[1], &end, 10);
        if (argc > 2 || argv[1][0] < '0' || argv[1][0] > '9' || errno != 0 || *end != '\0' ||
            v == 0 || v > MAX_N) {
            fprintf(stderr, "usage: %s [N 1..%zu]\n", argv[0], MAX_N);
            return 2;
        }
        n = (size_t)v;
    }
    int rc = 3;
    int64_t *x = xmalloc(n * sizeof *x), *ref = xmalloc(n * sizeof *ref);
    int64_t *y = xmalloc(n * sizeof *y);
    int64_t *offset = xmalloc(((size_t)omp_get_max_threads() + 1) * sizeof *offset);
    if (x == NULL || ref == NULL || y == NULL || offset == NULL) {
        fprintf(stderr, "allocation failed for N = %zu\n", n);
        goto out;
    }
#pragma omp parallel for default(none) shared(x, y, ref, n) schedule(static)
    for (size_t i = 0; i < n; i++) {
        x[i] = (int64_t)(i * 2654435761u % 1000);
        y[i] = ref[i] = -1; /* first touch, so page faults are not timed */
    }

    int threads = 0;
#pragma omp parallel default(none) shared(threads)
#pragma omp single
    threads = omp_get_num_threads(); /* the real team, not omp_get_max_threads() */

    double t = now();
    scan_serial(x, ref, n);
    t = now() - t;
    printf("n %zu, %d threads\n", n, threads);
    if ((rc = check("serial", t, ref, ref, n)) != 0)
        goto out;
    t = now();
    scan_omp(x, y, n);
    t = now() - t;
    if ((rc = check("omp scan", t, y, ref, n)) != 0)
        goto out;
    memset(y, -1, n * sizeof *y);
    t = now();
    scan_two_pass(x, y, n, offset);
    t = now() - t;
#ifdef SCAN_BREAK
    y[n - 1]++; /* test-only broken build */
#endif
    if ((rc = check("two pass", t, y, ref, n)) != 0)
        goto out;

    size_t m = 0;
    for (size_t i = 0; i < n; i++)
        if (keep(x[i]))
            ref[m++] = x[i];
    t = now();
    size_t k = filter(x, y, n, offset);
    t = now() - t;
    if (k != m) {
        fprintf(stderr, "FAIL: filter kept %zu elements, expected %zu\n", k, m);
        rc = 1;
        goto out;
    }
    if ((rc = check("filter", t, y, ref, m)) != 0)
        goto out;
    printf("ok: all versions match the serial result, %zu elements kept\n", m);
out:
    free(x);
    free(ref);
    free(y);
    free(offset);
    return rc;
}
