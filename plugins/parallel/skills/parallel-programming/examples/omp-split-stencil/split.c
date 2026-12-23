/* A two-step stencil that is called from inside a parallel region ("orphaned"), so its data
 * sharing comes from the declarations and not from clauses.
 *
 *   x faces  row j needs only row j of a, so each thread keeps one private row buffer
 *   y faces  row j needs a[j] and a[j+1], which may belong to the next thread, so the array is
 *            shared: one thread allocates it, "single copyprivate" gives every thread the pointer
 *
 * The usual alternative, a "static" pointer, is shared by all callers: two teams that run the
 * routine at the same time overwrite each other's pointer. copyprivate does not have that problem.
 *
 * The method follows the split stencil of the book's Chapter 7; the code is new.
 *
 * Usage: split [NJ NI STEPS]  (default 1002 1002 50). Exit 0 ok, 1 results differ, 2 bad
 * arguments, 3 allocation failure. */
#include <errno.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_DIM 20000
#define MAX_STEPS 1000000

/* Test builds (-DSPLIT_TESTING) make the k-th call fail when SPLIT_FAIL_ALLOC=k. */
static void *xmalloc(size_t bytes)
{
#ifdef SPLIT_TESTING
    static long calls = 0;
    long call;
#pragma omp atomic capture
    call = ++calls;
    const char *e = getenv("SPLIT_FAIL_ALLOC");
    if (e != NULL && strtol(e, NULL, 10) == call)
        return NULL;
#endif
    return malloc(bytes);
}

/* Test builds make thread 0 slow: thread 1 needs its last face, and reads it unset without a
 * barrier. (Nobody needs a face from the last thread, so delaying that one would show nothing.) */
static void test_delay(void)
{
#ifdef SPLIT_TESTING
    if (omp_get_thread_num() == 0)
        nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL);
#endif
}

static inline void x_faces(const double *restrict a, double *restrict face, size_t ni)
{
    for (size_t i = 0; i < ni - 1; i++)
        face[i] = (a[i + 1] + a[i]) / 2.0;
}

static inline void y_faces(const double *restrict a, double *restrict face, size_t ni)
{
    for (size_t i = 1; i < ni - 1; i++)
        face[i] = (a[i + ni] + a[i]) / 2.0;
}

/* above holds the faces between row j-1 and row j, and the row after it in memory the faces between
 * j and j+1. */
static inline void update(double *restrict row, const double *restrict xf,
                          const double *restrict above, size_t ni)
{
    const double *below = above + ni;
    for (size_t i = 1; i < ni - 1; i++)
        row[i] = (row[i] + xf[i] + xf[i - 1] + below[i] + above[i]) / 5.0;
}

/* One step, called by every thread of a team (or outside a region, as a team of one). Returns 0,
 * or 3 on every thread if any allocation failed; then a is unchanged. */
static int split_step(double *a, size_t nj, size_t ni)
{
    int t = omp_get_thread_num(), p = omp_get_num_threads();
    /* Interior rows of this thread; nj <= MAX_DIM, so the products cannot overflow. */
    size_t lo = 1 + (nj - 2) * (size_t)t / (size_t)p;
    size_t hi = 1 + (nj - 2) * ((size_t)t + 1) / (size_t)p;

    double *xface = xmalloc(ni * sizeof *xface); /* private pointer, private memory */
    double *yface;                               /* private pointer, shared memory */
    int *failed;                                 /* shared flag, reached the same way */
    int flag;
#pragma omp single copyprivate(yface, failed)
    {
        yface = xmalloc((nj - 1) * ni * sizeof *yface);
        flag = yface == NULL;
        failed = &flag; /* lives on this thread's stack until the barriers below are passed */
    }
    if (xface == NULL) {
#pragma omp atomic write
        *failed = 1;
    }
#pragma omp barrier
    /* All threads must take the same branch: a thread that returned alone would leave the others
     * waiting in the next barrier. */
    int stop;
#pragma omp atomic read
    stop = *failed;
#pragma omp barrier
    if (!stop) {
        test_delay();
        for (size_t j = t == 0 ? 0 : lo; j < hi; j++)
            y_faces(a + j * ni, yface + j * ni, ni);
        /* Row lo reads the face of row lo - 1 from the previous thread, and the update below
         * overwrites a row that the previous thread still needs for its last face. */
#ifndef SPLIT_BREAK
#pragma omp barrier
#endif
        for (size_t j = lo; j < hi; j++) {
            x_faces(a + j * ni, xface, ni);
            update(a + j * ni, xface, yface + (j - 1) * ni, ni);
        }
        /* Nobody may free yface, or start the next step, before all threads are done. */
#pragma omp barrier
    }
#pragma omp single
    free(yface);
    free(xface);
    return stop ? 3 : 0;
}

static void init(double *a, size_t nj, size_t ni)
{
#pragma omp parallel for default(none) shared(a, nj, ni) schedule(static)
    for (size_t j = 0; j < nj; j++)
        for (size_t i = 0; i < ni; i++)
            a[j * ni + i] = (double)((j * 31 + i * 17) % 101);
}

/* Test builds run two teams at the same time, each on its own array. A "static" face pointer in
 * split_step would be shared by both teams. Returns the number of teams with a wrong result. */
static int two_teams(const double *ref, size_t nj, size_t ni, long steps)
{
    int bad = 0;
#ifdef SPLIT_TESTING
    omp_set_max_active_levels(2);
#pragma omp parallel num_threads(2) default(none) shared(ref, nj, ni, steps) reduction(+ : bad)
    {
        double *b = malloc(nj * ni * sizeof *b);
        int err = b == NULL;
        if (!err) {
            init(b, nj, ni);
#pragma omp parallel num_threads(2) default(none) shared(b, nj, ni, steps) reduction(| : err)
            {
                int e = 0;
                for (long s = 0; s < steps && e == 0; s++)
                    e = split_step(b, nj, ni);
                err |= e;
            }
        }
        bad += err || memcmp(ref, b, nj * ni * sizeof *b) != 0;
        free(b);
    }
#else
    (void)ref, (void)nj, (void)ni, (void)steps;
#endif
    return bad;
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
    long anj = 1002, ani = 1002, steps = 50;
    if (argc != 1 && (argc != 4 || !parse(argv[1], 3, MAX_DIM, &anj) ||
                      !parse(argv[2], 3, MAX_DIM, &ani) || !parse(argv[3], 1, MAX_STEPS, &steps))) {
        fprintf(stderr, "usage: %s [NJ 3..%d NI 3..%d STEPS 1..%d]\n", argv[0], MAX_DIM, MAX_DIM,
                MAX_STEPS);
        return 2;
    }
    size_t nj = (size_t)anj, ni = (size_t)ani;
    int rc = 3, threads = 0;
    double *ref = malloc(nj * ni * sizeof *ref), *a = malloc(nj * ni * sizeof *a);
    if (ref == NULL || a == NULL)
        goto out;

    init(ref, nj, ni);
    init(a, nj, ni);
    double t0 = omp_get_wtime();
    rc = 0;
    for (long s = 0; s < steps && rc == 0; s++)
        rc = split_step(ref, nj, ni); /* outside a parallel region: a team of one thread */
    double t1 = omp_get_wtime();
    if (rc != 0)
        goto out;

#pragma omp parallel default(none) shared(a, nj, ni, steps, threads) reduction(max : rc)
    {
#pragma omp single
        threads = omp_get_num_threads();
        int err = 0; /* not rc: the private copy of a max reduction starts at INT_MIN, not 0 */
        for (long s = 0; s < steps && err == 0; s++)
            err = split_step(a, nj, ni);
        rc = err;
    }
    double t2 = omp_get_wtime();
    if (rc != 0)
        goto out;

    printf("%zu x %zu, %ld steps: serial %.3f ms, %d threads %.3f ms\n", nj, ni, steps,
           1e3 * (t1 - t0), threads, 1e3 * (t2 - t1));
    if (memcmp(ref, a, nj * ni * sizeof *a) != 0) {
        fprintf(stderr, "FAIL: the threaded result differs from the serial result\n");
        rc = 1;
    } else if (nj == 3 && ni == 9 && steps == 1 && ref[9 + 5] != 176.0 / 5.0) {
        /* Both runs share the kernels, so check one cell by hand: it starts as 15 with the
         * neighbors 99, 32, 85 and 46, so its faces are 57, 23.5, 50 and 30.5. */
        fprintf(stderr, "FAIL: cell (1, 5) is %g, expected 35.2\n", ref[9 + 5]);
        rc = 1;
    } else if (two_teams(ref, nj, ni, steps) != 0) {
        fprintf(stderr, "FAIL: two teams at the same time disturb each other\n");
        rc = 1;
    } else {
        puts("ok: results are identical bit for bit");
    }
out:
    if (rc == 3)
        fprintf(stderr, "allocation failed for %zu x %zu\n", nj, ni);
    free(ref);
    free(a);
    return rc;
}
