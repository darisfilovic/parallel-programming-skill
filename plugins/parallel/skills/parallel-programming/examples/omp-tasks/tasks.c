/* Recursive pairwise sum with OpenMP tasks and a cutoff.
 *
 * A task is worth creating only if it does much more work than the runtime spends on it (roughly a
 * microsecond), so ranges of up to CUTOFF elements, some 30 us of work, go to a plain serial function.
 * A final clause alone is not enough: the runtime still handles every task below the cutoff. The tree depends only on n
 * and CUTOFF, not on the threads, so the result has the same bits for every thread count.
 *
 * Usage: tasks [N]  (default 2^24). Exit 0 ok, 1 wrong result or task count, 2 bad arguments, 3
 * allocation or clock failure. */
#include <errno.h>
#include <math.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CUTOFF 65536
#define MAX_N (1L << 28)

static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return NAN;
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* Test builds count the tasks that another thread may run. Such a task is not in a final region. */
#ifdef TASKS_COUNT
static long deferrable;
static int team;    /* threads that could take a task */
static int creator; /* the thread that starts the tree */
static int moved;   /* did another thread run a task? */
static void count_task(void)
{
    if (!omp_in_final()) {
#pragma omp atomic
        deferrable++;
    }
    /* Slow tasks give the idle threads time to take one. */
    nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
    if (omp_get_thread_num() != creator) {
#pragma omp atomic write
        moved = 1;
    }
}
static void note_team(void)
{
    team = omp_get_num_threads();
    creator = omp_get_thread_num();
}
#else
static void count_task(void) {}
static void note_team(void) {}
#endif

/* Sum of v[lo..hi). Both halves meet at mid, so no element is lost when the size is odd. */
static double sum_serial(const double *v, long lo, long hi)
{
    long n = hi - lo;
    if (n <= 8) {
        double s = 0.0;
        for (long i = lo; i < hi; i++)
            s += v[i];
        return s;
    }
    long mid = lo + n / 2;
    return sum_serial(v, lo, mid) + sum_serial(v, mid, hi);
}

static double sum_task(const double *v, long lo, long hi)
{
    long n = hi - lo;
    if (n <= CUTOFF)
        return sum_serial(v, lo, hi);
    long mid = lo + n / 2;
    double left, right;
    /* left lives on this stack frame. That is safe because taskwait below waits for the task. */
#ifdef TASKS_BREAK
    /* The inverted condition: everything below the first task runs as part of it. */
#pragma omp task default(none) shared(left) firstprivate(v, lo, mid) final(n > CUTOFF)
#else
#pragma omp task default(none) shared(left) firstprivate(v, lo, mid)
#endif
    {
        count_task();
        left = sum_task(v, lo, mid);
    }
    right = sum_task(v, mid, hi); /* this thread does the other half itself */
#pragma omp taskwait
    return left + right;
}

static double sum_parallel(const double *v, long n)
{
    double s = 0.0;
    /* One thread creates the tree; the others take tasks while they wait at the end of single. */
#pragma omp parallel default(none) shared(v, n, s)
#pragma omp single
    {
        note_team();
        s = sum_task(v, 0, n);
    }
    return s;
}

#ifdef TASKS_COUNT
/* One task for every range above the cutoff. */
static long expected_tasks(long n)
{
    return n <= CUTOFF ? 0 : 1 + expected_tasks(n / 2) + expected_tasks(n - n / 2);
}
#endif

int main(int argc, char *argv[])
{
    long n = 1L << 24;
    if (argc > 1) {
        char *end;
        errno = 0;
        n = strtol(argv[1], &end, 10);
        if (argc > 2 || argv[1][0] < '0' || argv[1][0] > '9' || *end != '\0' || errno != 0 ||
            n < 1 || n > MAX_N) {
            fprintf(stderr, "usage: %s [N 1..%ld]\n", argv[0], MAX_N);
            return 2;
        }
    }
    double *v = malloc((size_t)n * sizeof *v);
    if (v == NULL) {
        fprintf(stderr, "allocation failed for N = %ld\n", n);
        return 3;
    }
    int rc = 1;

    /* Small integers add exactly, so a lost or repeated element cannot hide in the rounding. */
    double exact = 0.0;
    for (long i = 0; i < n; i++) {
        v[i] = (double)(i % 1000 + 1);
        exact += v[i];
    }
    double s = sum_parallel(v, n);
    if (s != exact) {
        fprintf(stderr, "FAIL: sum of integers is %.0f, expected %.0f\n", s, exact);
        goto out;
    }
#ifdef TASKS_COUNT
    if (team != omp_get_max_threads()) {
        fprintf(stderr, "FAIL: a team of %d threads, expected %d\n", team, omp_get_max_threads());
        goto out;
    }
    long want = expected_tasks(n);
    if (deferrable != want) {
        fprintf(stderr, "FAIL: %ld tasks can move to another thread, expected %ld\n", deferrable,
                want);
        goto out;
    }
    if (want >= 15 && team > 1 && !moved) {
        fprintf(stderr, "FAIL: no task ran on another thread\n");
        goto out;
    }
#endif

    /* Values that round: serial and parallel must still agree in every bit. */
    for (long i = 0; i < n; i++)
        v[i] = 1.0 / (double)(i + 1);
    double t0 = now();
    double serial = sum_serial(v, 0, n);
    double t1 = now();
    double parallel = sum_parallel(v, n);
    double t2 = now();
    if (!(t1 >= t0 && t2 >= t1)) { /* also true for NaN */
        fprintf(stderr, "clock_gettime failed\n");
        rc = 3;
        goto out;
    }
    printf("n %ld, up to %d threads: serial %.3f ms, tasks %.3f ms\n", n, omp_get_max_threads(),
           1e3 * (t1 - t0), 1e3 * (t2 - t1));
    if (memcmp(&serial, &parallel, sizeof serial) != 0) {
        fprintf(stderr, "FAIL: %.17g with tasks, %.17g serial\n", parallel, serial);
        goto out;
    }
    printf("ok: harmonic sum %.17g, same bits with tasks\n", parallel);
    rc = 0;
out:
    free(v);
    return rc;
}
