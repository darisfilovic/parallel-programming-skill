/* Array of structures (AoS), structure of arrays (SoA) and AoSoA for one loop that reads two of
 * eight particle fields: the center of mass in x, sum(mass * x) / sum(mass).
 *
 * The model: AoS moves the whole 64-byte structure per particle (one cache line) but uses 16
 * bytes of it; SoA and AoSoA move only the 16 bytes they use. For arrays far larger than the
 * last-level cache the loop is memory bound, so SoA can approach 4x the AoS speed.
 *
 * Measured on a desktop x86 CPU (gcc 16 and clang 21, -O2, 32M particles): SoA 4.3x faster
 * than AoS, as modeled, but AoSoA with V = 8 only about 1.2 to 1.35x, with aligned and padded
 * blocks. The shortfall is in the core, not in memory: with all data in L1 cache the AoSoA loop
 * still ran about 3x slower than SoA. It comes from the short 8-element inner loop (per-block
 * loop and reduction overhead; keeping the accumulators across blocks did not help, and the
 * exact cause was not pinned down without a profiler). Longer blocks (V = 1024) came close to
 * SoA. Measure before choosing AoSoA; it pays off when other kernels use all fields of a
 * particle together.
 *
 * Usage: layout [N] [REPEATS]   (defaults 8000000 particles, 5 repeats; N a multiple of 8)
 * Prints the model, the minimum time of each layout and checks that all three agree within a
 * relative tolerance (the SIMD reduction sums in a different order). Exit 0 ok, 1 wrong result,
 * 2 bad arguments, 3 allocation or clock failure. */
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* 7 doubles + 1 int = 60 bytes, padded to 64 on 64-bit ABIs where double is 8-byte aligned. */
struct particle {
    double x, y, z, vx, vy, vz, mass;
    int id;
};

struct particles_soa {
    double *x, *y, *z, *vx, *vy, *vz, *mass;
    int *id;
};

#define V 8 /* AoSoA block: 8 doubles = one 64-byte cache line, one or two SIMD registers */
/* 7 x 64 + 32 bytes, padded to 512 so that every field block of a 64-byte aligned array starts
 * on a cache line; otherwise x[8] and mass[8] would each straddle two lines. */
struct particle_block {
    double x[V], y[V], z[V], vx[V], vy[V], vz[V], mass[V];
    int id[V];
    int pad[V];
};
_Static_assert(sizeof(struct particle_block) % 64 == 0, "block must fill whole cache lines");

/* Seconds on the monotonic clock, or NAN if the clock cannot be read. */
static double now(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return NAN;
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* malloc, or aligned_alloc when align > 0. Test builds (-DLAYOUT_TESTING) make the k-th call
 * fail when LAYOUT_FAIL_ALLOC=k, so every allocation-failure path can be exercised. */
static void *xalloc(size_t align, size_t bytes)
{
#ifdef LAYOUT_TESTING
    static long calls = 0, fail_at = -1;
    if (fail_at < 0) {
        const char *e = getenv("LAYOUT_FAIL_ALLOC");
        fail_at = e != NULL ? strtol(e, NULL, 10) : 0;
    }
    if (++calls == fail_at)
        return NULL;
#endif
    return align > 0 ? aligned_alloc(align, bytes) : malloc(bytes);
}

static double pos_x(size_t i) { return (double)(i % 1000) * 1e-3; }
static double mass_of(size_t i) { return 1.0 + (double)(i % 7); }

static double com_aos(const struct particle *p, size_t n)
{
    double mx = 0.0, m = 0.0;
    /* Same SIMD reduction as the others: only the layout differs. Strided fields need gathers
     * or scalar loads, so the compiler may not vectorize this loop. */
#pragma omp simd reduction(+ : mx, m)
    for (size_t i = 0; i < n; i++) {
        mx += p[i].mass * p[i].x;
        m += p[i].mass;
    }
    return mx / m;
}

static double com_soa(const struct particles_soa *s, size_t n)
{
    const double *restrict x = s->x, *restrict mass = s->mass;
    double mx = 0.0, m = 0.0;
#pragma omp simd reduction(+ : mx, m)
    for (size_t i = 0; i < n; i++) {
        mx += mass[i] * x[i];
        m += mass[i];
    }
#ifdef LAYOUT_BREAK_NAN
    return NAN; /* test-only broken build: a NaN result must fail the check */
#endif
    return mx / m;
}

static double com_aosoa(const struct particle_block *b, size_t nblocks)
{
    double mx = 0.0, m = 0.0;
    for (size_t j = 0; j < nblocks; j++) {
#pragma omp simd reduction(+ : mx, m)
#ifdef LAYOUT_BREAK
        /* Test-only broken build: skips the last element of each block. */
        for (size_t i = 0; i < V - 1; i++) {
#else
        for (size_t i = 0; i < V; i++) { /* contiguous inner block: vectorizes */
#endif
            mx += b[j].mass[i] * b[j].x[i];
            m += b[j].mass[i];
        }
    }
    return mx / m;
}

/* Strict unsigned parse: digits only, no sign, no overflow. */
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

int main(int argc, char *argv[])
{
    size_t n = 8000000, reps = 5;
    if (argc > 3 || (argc > 1 && parse_size(argv[1], &n) != 0) ||
        (argc > 2 && parse_size(argv[2], &reps) != 0) || n == 0 || n % V != 0 ||
        n > SIZE_MAX / sizeof(struct particle) || reps == 0 || reps > 1000) {
        fprintf(stderr, "usage: %s [N multiple of %d] [REPEATS 1..1000]\n", argv[0], V);
        return 2;
    }

    /* Ten allocations; n * 64 cannot overflow after the check above. */
    struct particle *aos = xalloc(0, n * sizeof *aos);
    struct particles_soa soa = {
        xalloc(0, n * sizeof(double)), xalloc(0, n * sizeof(double)),
        xalloc(0, n * sizeof(double)), xalloc(0, n * sizeof(double)),
        xalloc(0, n * sizeof(double)), xalloc(0, n * sizeof(double)),
        xalloc(0, n * sizeof(double)), xalloc(0, n * sizeof(int))};
    struct particle_block *blk = xalloc(64, n / V * sizeof *blk); /* size: multiple of 64 */
    int rc = 3;
    if (aos == NULL || blk == NULL || soa.x == NULL || soa.y == NULL || soa.z == NULL ||
        soa.vx == NULL || soa.vy == NULL || soa.vz == NULL || soa.mass == NULL ||
        soa.id == NULL) {
        fprintf(stderr, "allocation failed for N = %zu\n", n);
        goto out;
    }

    for (size_t i = 0; i < n; i++) {
        double x = pos_x(i), mass = mass_of(i);
        aos[i] = (struct particle){x, 0.5, 0.25, 0.0, 0.0, 0.0, mass, (int)(i % 1000000)};
        soa.x[i] = x;
        soa.y[i] = 0.5;
        soa.z[i] = 0.25;
        soa.vx[i] = soa.vy[i] = soa.vz[i] = 0.0;
        soa.mass[i] = mass;
        soa.id[i] = (int)(i % 1000000);
        struct particle_block *b = &blk[i / V];
        size_t k = i % V;
        b->x[k] = x;
        b->y[k] = 0.5;
        b->z[k] = 0.25;
        b->vx[k] = b->vy[k] = b->vz[k] = 0.0;
        b->mass[k] = mass;
        b->id[k] = (int)(i % 1000000);
    }

    printf("struct particle: %zu bytes; the loop uses 16 of them\n", sizeof(struct particle));
    printf("model bytes per particle: AoS %zu, SoA 16, AoSoA 16\n", sizeof(struct particle));

    double t_aos = INFINITY, t_soa = INFINITY, t_aosoa = INFINITY;
    double r_aos = 0.0, r_soa = 0.0, r_aosoa = 0.0;
    for (size_t r = 0; r < reps; r++) {
        double t0 = now();
        r_aos = com_aos(aos, n);
        double t1 = now();
        r_soa = com_soa(&soa, n);
        double t2 = now();
        r_aosoa = com_aosoa(blk, n / V);
        double t3 = now();
        /* "!(x >= 0)" is also true for NaN, so a failed clock read cannot pass. */
        if (!(t1 - t0 >= 0.0) || !(t2 - t1 >= 0.0) || !(t3 - t2 >= 0.0)) {
            fprintf(stderr, "clock_gettime failed\n");
            goto out;
        }
        t_aos = fmin(t_aos, t1 - t0);
        t_soa = fmin(t_soa, t2 - t1);
        t_aosoa = fmin(t_aosoa, t3 - t2);
    }

    printf("N %zu, min of %zu runs: AoS %.3f ms, SoA %.3f ms, AoSoA %.3f ms\n", n, reps,
           1e3 * t_aos, 1e3 * t_soa, 1e3 * t_aosoa);
    printf("speedup over AoS: SoA %.2fx, AoSoA %.2fx\n", t_aos / t_soa, t_aos / t_aosoa);

    /* All terms are positive, so the relative rounding error of each sum stays below about
     * n * DBL_EPSILON whatever the summation order. */
    const double tol = 4.0 * (double)n * DBL_EPSILON;
    /* Written so that a NaN in any result fails: every comparison with NaN is false. */
    if (!isfinite(r_aos) || !(fabs(r_soa - r_aos) <= tol * fabs(r_aos)) ||
        !(fabs(r_aosoa - r_aos) <= tol * fabs(r_aos))) {
        fprintf(stderr, "FAIL: results differ: AoS %.17g SoA %.17g AoSoA %.17g\n", r_aos, r_soa,
                r_aosoa);
        rc = 1;
        goto out;
    }
    printf("ok: center of mass x = %.6f in all three layouts\n", r_aos);
    rc = 0;
out:
    free(aos);
    free(blk);
    free(soa.x);
    free(soa.y);
    free(soa.z);
    free(soa.vx);
    free(soa.vy);
    free(soa.vz);
    free(soa.mass);
    free(soa.id);
    return rc;
}
