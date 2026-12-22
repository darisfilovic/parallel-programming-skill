/* Checks the vector kernels against the scalar build and prints the speedup.
 * Usage: simd_loops [cells], default 20000 (fits in the L2 cache of most CPUs: from main memory
 * the bandwidth would limit both versions and hide the gain).
 * Exit status: 0 ok, 1 wrong result, 2 usage, 3 out of memory, 4 CPU too old for this build. */
#include "kernels.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { REPEATS = 200 };
static const double G = 9.80, SIGMA = 0.95;

typedef struct {
    int n;
    int *type;
    double *H, *U, *V, *dx, *dy;
} mesh;

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1e3 * (double)t.tv_sec + 1e-6 * (double)t.tv_nsec;
}

/* Every seventh cell is a boundary cell. Its values would spoil the result if the mask failed: a
 * negative depth (sqrt gives NaN), a zero width (time step 0) or a negative width. */
static void fill(const mesh *m)
{
    static const double ghost_dx[3] = {0.5, 0.0, -0.25};
    for (int i = 0; i < m->n; i++) {
        int real = i % 7 != 3, kind = i / 7 % 3;
        m->type[i] = real ? REAL_CELL : 0;
        m->H[i] = real || kind != 0 ? 10.0 + 5.0 * sin(0.01 * i) : -1.0;
        m->U[i] = cos(0.02 * i);
        m->V[i] = -sin(0.03 * i);
        m->dx[i] = real ? 0.5 + 1e-3 * (i % 100) : ghost_dx[kind];
        m->dy[i] = 0.5;
    }
}

static double run_dt(timestep_fn *f, const mesh *m, double *best)
{
    double dt = 0.0;
    timestep_fn *volatile call = f; /* keeps the compiler from hoisting the call */
    *best = INFINITY;
    for (int r = 0; r < REPEATS; r++) {
        double t = now_ms();
        dt = call(m->n, G, SIGMA, m->type, m->H, m->U, m->V, m->dx, m->dy);
        t = now_ms() - t;
        if (t < *best)
            *best = t;
    }
    return dt;
}

static double run_mass(mass_fn *f, const mesh *m, double *best)
{
    double sum = 0.0;
    mass_fn *volatile call = f;
    *best = INFINITY;
    for (int r = 0; r < REPEATS; r++) {
        double t = now_ms();
        sum = call(m->n, m->type, m->H, m->dx, m->dy);
        t = now_ms() - t;
        if (t < *best)
            *best = t;
    }
    return sum;
}

static int check(const char *name, double got, double want, double tol, double ts, double tv)
{
    printf("%-20s %.17g  scalar %.4f ms  vector %.4f ms  %.2fx\n", name, got, ts, tv, ts / tv);
    if (fabs(got - want) <= tol)
        return 0;
    fprintf(stderr, "FAIL: %s returns %.17g, expected %.17g\n", name, got, want);
    return 1;
}

/* Makes each real cell the minimum once, so a kernel that skips any cell is noticed. */
static int every_cell(const mesh *m)
{
    int bad = 0, n = m->n < 1000 ? m->n : 1000;
    for (int i = 0; i < n; i++) {
        if (i % 7 == 3)
            continue;
        double u = m->U[i], w = sqrt(G * m->H[i]);
        m->U[i] = 1000.0;
        double want = SIGMA / ((1000.0 + w) / m->dx[i] + (fabs(m->V[i]) + w) / m->dy[i]);
        double a = timestep_reduction_vector(n, G, SIGMA, m->type, m->H, m->U, m->V, m->dx, m->dy);
        double b = timestep_blocked_vector(n, G, SIGMA, m->type, m->H, m->U, m->V, m->dx, m->dy);
        m->U[i] = u;
        if (fabs(a - want) > 1e-14 || fabs(b - want) > 1e-14) {
            fprintf(stderr, "FAIL: minimum in cell %d: %.17g and %.17g, expected %.17g\n", i, a, b, want);
            bad = 1;
        }
    }
    return bad;
}

static int run(const mesh *m)
{
    int bad = 0;
    double ts, tv;
    fill(m);
    /* Independent of both kernels: the definition, cell by cell. */
    double want = NO_LIMIT, mass = 0.0;
    for (int i = 0; i < m->n; i++) {
        if (i % 7 == 3)
            continue;
        double w = sqrt(G * m->H[i]);
        want = fmin(want, SIGMA / ((fabs(m->U[i]) + w) / m->dx[i] + (fabs(m->V[i]) + w) / m->dy[i]));
        mass += m->H[i] * m->dx[i] * m->dy[i];
    }
    double s = run_dt(timestep_reduction_scalar, m, &ts);
    double v = run_dt(timestep_reduction_vector, m, &tv);
    bad |= check("scalar reference", s, want, 1e-14, ts, ts);
    bad |= check("timestep reduction", v, s, 0.0, ts, tv);
    double b = run_dt(timestep_blocked_vector, m, &tv);
    bad |= check("timestep blocked", b, s, 0.0, ts, tv);
    s = run_mass(mass_sum_scalar, m, &ts);
    bad |= check("scalar mass sum", s, mass, 1e-12 * mass, ts, ts);
    v = run_mass(mass_sum_vector, m, &tv);
    bad |= check("mass sum", v, mass, 1e-12 * mass, ts, tv);

    bad |= every_cell(m);

    /* A NaN depth in a real cell is skipped by every version, like dt < mindt in scalar code. */
    if (m->n > 0) {
        m->H[0] = NAN;
        s = run_dt(timestep_reduction_scalar, m, &ts);
        v = run_dt(timestep_reduction_vector, m, &tv);
        bad |= check("reduction with NaN", v, s, 0.0, ts, tv);
        b = run_dt(timestep_blocked_vector, m, &tv);
        bad |= check("blocked with NaN", b, s, 0.0, ts, tv);
    }
    return bad;
}

int main(int argc, char **argv)
{
    long n = 20000;
    if (argc > 1) {
        char *end;
        errno = 0;
        n = strtol(argv[1], &end, 10);
        if (argc > 2 || errno || end == argv[1] || *end || n < 0 || n > 100000000) {
            fprintf(stderr, "usage: simd_loops [cells, 0 to 100000000]\n");
            return 2;
        }
    }
    int cpu_ok = 1;
#if defined(__x86_64__) && defined(__AVX2__)
    cpu_ok = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#endif
#if defined(__x86_64__) && defined(__AVX512F__)
    cpu_ok = cpu_ok && __builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512vl") &&
             __builtin_cpu_supports("avx512bw") && __builtin_cpu_supports("avx512dq");
#endif
    if (!cpu_ok) {
        fprintf(stderr, "this CPU lacks the instructions of this build; rebuild with another ISA\n");
        return 4;
    }
    size_t len = n > 0 ? (size_t)n : 1;
    mesh m = {(int)n,
              malloc(len * sizeof(int)),
              malloc(len * sizeof(double)),
              malloc(len * sizeof(double)),
              malloc(len * sizeof(double)),
              malloc(len * sizeof(double)),
              malloc(len * sizeof(double))};
    int rc = 3;
    if (m.type && m.H && m.U && m.V && m.dx && m.dy)
        rc = run(&m);
    else
        fprintf(stderr, "allocation failed for %ld cells\n", n);
    free(m.type);
    free(m.H);
    free(m.U);
    free(m.V);
    free(m.dx);
    free(m.dy);
    return rc;
}
