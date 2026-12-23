/* A 5-point Jacobi stencil in four versions, from serial to high-level OpenMP.
 *
 *   serial      the reference
 *   loop        "omp parallel for" on the sweep: one region per iteration
 *   region      one region around the time loop; "omp for" inside; one thread swaps the pointers
 *   high level  each thread computes its rows once and swaps its own private pointers; the only
 *               synchronization is one barrier per iteration
 *
 * Every version calls the same row kernel, so the results must be identical bit for bit for any
 * number of threads. Timings include the initialization (first touch) and are not asserted.
 *
 * Usage: stencil [NJ NI ITERATIONS]  (default 1002 1002 200). Exit 0 ok, 1 results differ, 2 bad
 * arguments, 3 allocation or clock failure. */
#include <errno.h>
#include <math.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_DIM 20000
#define MAX_ITER 1000000

typedef struct {
    size_t nj, ni;
    int iters;
    double *x, *y; /* nj * ni values each, row major */
} grid;

static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return NAN;
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* Test builds sleep here, so a thread that does not wait for the swap reads the old pointers. */
static void test_delay(void)
{
#ifdef STENCIL_TESTING
    nanosleep(&(struct timespec){.tv_nsec = 2000000}, NULL);
#endif
}

/* The start values are the same however the rows are split. Boundary cells keep them forever. */
static void init_rows(const grid *g, size_t lo, size_t hi)
{
    for (size_t j = lo; j < hi; j++)
        for (size_t i = 0; i < g->ni; i++)
            g->x[j * g->ni + i] = g->y[j * g->ni + i] = (double)((j * 31 + i * 17) % 101);
}

/* Test builds note which threads swept a row, so a version that runs serially cannot pass. */
#ifdef STENCIL_TESTING
static int swept[1024];
static void mark_thread(void)
{
    int t = omp_get_thread_num();
    if (t < 1024) {
#pragma omp atomic write
        swept[t] = 1;
    }
}
#else
static inline void mark_thread(void) {}
#endif

static inline void sweep_row(const double *restrict x, double *restrict y, size_t ni, size_t j)
{
    const double *mid = x + j * ni, *up = mid - ni, *down = mid + ni;
    double *out = y + j * ni;
    mark_thread();
    for (size_t i = 1; i < ni - 1; i++)
        out[i] = (mid[i] + mid[i - 1] + mid[i + 1] + up[i] + down[i]) / 5.0;
}

/* Each solver returns the array that holds the result: x after an even number of iterations. */
static double *solve_serial(const grid *g)
{
    double *x = g->x, *y = g->y;
    init_rows(g, 0, g->nj);
    for (int it = 0; it < g->iters; it++) {
        for (size_t j = 1; j < g->nj - 1; j++)
            sweep_row(x, y, g->ni, j);
        double *t = x;
        x = y;
        y = t;
    }
    return x;
}

static double *solve_loop(const grid *g)
{
    double *x = g->x, *y = g->y;
    /* First touch: the same static split of the rows as in the sweep (one row is off). */
#pragma omp parallel for default(none) shared(g) schedule(static)
    for (size_t j = 0; j < g->nj; j++)
        init_rows(g, j, j + 1);
    for (int it = 0; it < g->iters; it++) {
#pragma omp parallel for default(none) shared(g, x, y) schedule(static)
        for (size_t j = 1; j < g->nj - 1; j++)
            sweep_row(x, y, g->ni, j);
        double *t = x;
        x = y;
        y = t;
    }
    return x;
}

static double *solve_region(const grid *g)
{
    double *x = g->x, *y = g->y; /* shared by the team */
#pragma omp parallel default(none) shared(g, x, y)
    {
#pragma omp for schedule(static)
        for (size_t j = 0; j < g->nj; j++)
            init_rows(g, j, j + 1);
        for (int it = 0; it < g->iters; it++) {
#pragma omp for schedule(static)
            for (size_t j = 1; j < g->nj - 1; j++)
                sweep_row(x, y, g->ni, j);
            /* The barrier of "omp for" protects the swap from the sweep above. The barrier of
             * "single" protects the next sweep from the swap: without it the other threads start
             * the next iteration with the old pointers. */
#ifdef STENCIL_BREAK
#pragma omp single nowait
#else
#pragma omp single
#endif
            {
                test_delay();
                double *t = x;
                x = y;
                y = t;
            }
        }
    }
    return x;
}

/* Thread t of p owns rows [n*t/p, n*(t+1)/p). The product cannot overflow: n <= MAX_DIM. */
static size_t split(size_t n, int t, int p)
{
    return n * (size_t)t / (size_t)p;
}

static double *solve_high_level(const grid *g)
{
#pragma omp parallel default(none) shared(g)
    {
        int t = omp_get_thread_num(), p = omp_get_num_threads();
        size_t interior = g->nj - 2;
        size_t lo = 1 + split(interior, t, p), hi = 1 + split(interior, t + 1, p);
        /* The first and the last thread also initialize the boundary rows. */
        init_rows(g, t == 0 ? 0 : lo, t == p - 1 ? g->nj : hi);
#pragma omp barrier
        double *x = g->x, *y = g->y; /* private: every thread swaps its own copy */
        for (int it = 0; it < g->iters; it++) {
            for (size_t j = lo; j < hi; j++)
                sweep_row(x, y, g->ni, j);
            double *tmp = x;
            x = y;
            y = tmp;
            /* The next sweep reads the neighbors' edge rows, so all threads must be done. */
#pragma omp barrier
        }
    }
    return g->iters % 2 == 0 ? g->x : g->y;
}

static int run(const char *name, double *(*solve)(const grid *), const grid *g, double *ref)
{
#ifdef STENCIL_TESTING
    memset(swept, 0, sizeof swept);
#endif
    double t = now();
    const double *result = solve(g);
    t = now() - t;
    if (!(t >= 0.0)) { /* also true for NaN */
        fprintf(stderr, "clock_gettime failed\n");
        return 3;
    }
    printf("%-10s %9.3f ms\n", name, 1e3 * t);
#ifdef STENCIL_TESTING
    int used = 0, want = solve == solve_serial ? 1 : omp_get_max_threads();
    for (int i = 0; i < 1024; i++)
        used += swept[i];
    if ((size_t)want > g->nj - 2)
        want = (int)(g->nj - 2);
    if (used != want) {
        fprintf(stderr, "FAIL: %s used %d threads, expected %d\n", name, used, want);
        return 1;
    }
#endif
    size_t bytes = g->nj * g->ni * sizeof *ref;
    if (solve == solve_serial) {
        memcpy(ref, result, bytes);
        /* All versions share one kernel, so check it once by hand: cell (1, 5) starts as 15 with
         * the neighbors 99, 32, 85 and 46. */
        if (g->nj == 3 && g->ni == 9 && g->iters == 1 && ref[9 + 5] != 277.0 / 5.0) {
            fprintf(stderr, "FAIL: cell (1, 5) is %g, expected 55.4\n", ref[9 + 5]);
            return 1;
        }
    } else if (memcmp(ref, result, bytes) != 0) {
        fprintf(stderr, "FAIL: %s differs from the serial result\n", name);
        return 1;
    }
    return 0;
}

static int parse(const char *s, long min, long max, long *out)
{
    char *end;
    errno = 0;
    *out = strtol(s, &end, 10);
    return s[0] >= '0' && s[0] <= '9' && *end == '\0' && errno == 0 && *out >= min && *out <= max;
}

int main(int argc, char *argv[])
{
    long nj = 1002, ni = 1002, iters = 200;
    if (argc != 1 && (argc != 4 || !parse(argv[1], 3, MAX_DIM, &nj) ||
                      !parse(argv[2], 3, MAX_DIM, &ni) || !parse(argv[3], 1, MAX_ITER, &iters))) {
        fprintf(stderr, "usage: %s [NJ 3..%d NI 3..%d ITERATIONS 1..%d]\n", argv[0], MAX_DIM,
                MAX_DIM, MAX_ITER);
        return 2;
    }
    size_t cells = (size_t)nj * (size_t)ni;
    static const struct {
        const char *name;
        double *(*solve)(const grid *);
    } version[] = {{"serial", solve_serial},
                   {"loop", solve_loop},
                   {"region", solve_region},
                   {"high level", solve_high_level}};
    enum { VERSIONS = sizeof version / sizeof version[0] };
    /* Each version gets its own untouched arrays, allocated before any is used. In shared arrays
     * the serial run would touch every page first and decide where all versions find their data. */
    grid g[VERSIONS] = {0};
    int rc = 3, missing = 0;
    double *ref = malloc(cells * sizeof *ref);
    for (int v = 0; v < VERSIONS; v++) {
        g[v] = (grid){.nj = (size_t)nj, .ni = (size_t)ni, .iters = (int)iters};
        g[v].x = malloc(cells * sizeof *g[v].x);
        g[v].y = malloc(cells * sizeof *g[v].y);
        missing += g[v].x == NULL || g[v].y == NULL;
    }
    if (missing != 0 || ref == NULL) {
        fprintf(stderr, "allocation failed for %ld x %ld\n", nj, ni);
        goto out;
    }

    int threads = 0;
#pragma omp parallel default(none) shared(threads)
#pragma omp single
    threads = omp_get_num_threads();
    printf("%ld x %ld, %ld iterations, %d threads\n", nj, ni, iters, threads);

    rc = 0;
    for (int v = 0; v < VERSIONS && rc == 0; v++)
        rc = run(version[v].name, version[v].solve, &g[v], ref);
    if (rc == 0)
        puts("ok: all versions match the serial result bit for bit");
out:
    for (int v = 0; v < VERSIONS; v++) {
        free(g[v].x);
        free(g[v].y);
    }
    free(ref);
    return rc;
}
