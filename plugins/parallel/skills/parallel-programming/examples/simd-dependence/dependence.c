/* When "omp simd" is a false promise. The pragma does not ask the compiler to check anything: it
 * states that the iterations may run together. If they depend on each other, the program compiles
 * without a warning and returns wrong numbers, depending on compiler, flags and vector width.
 *
 * Every loop is compared with a serial version. Built with -DFALSE_PROMISE one loop
 * uses the bare pragma, and the comparison fails (checked by "make test").
 * Exit status: 0 ok, 1 wrong result, 2 usage, 4 CPU lacks the instructions of this build. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { N = 1003, BINS = 5, LANES = 8, BLOCK = 256 };

/* Two lanes can hit the same bin; with a bare "omp simd" on h[bin[i]] += 1.0 one update is lost.
 * gcc 16 and clang 21 then return wrong counts. gcc 11 and 13 leave the loop scalar, so the bug
 * stays hidden until the compiler is updated. Correct: one private histogram per lane, added up
 * at the end. Pays off when there are few bins. */
__attribute__((noinline)) static void histogram(int n, const int *restrict bin, double *restrict h)
{
    double part[BINS][LANES] = {{0.0}};
    int i = 0;
    for (; i + LANES <= n; i += LANES)
#pragma omp simd
        for (int k = 0; k < LANES; k++)
            part[bin[i + k]][k] += 1.0;
    for (; i < n; i++)
        h[bin[i]] += 1.0;
    for (int b = 0; b < BINS; b++)
        for (int k = 0; k < LANES; k++)
            h[b] += part[b][k];
}

/* The same histogram when the bin is expensive to compute: vectorize the computation, then update
 * in a plain scalar loop. "omp ordered simd" around the update says the same in one loop, but
 * clang before 21 ignores it and loses counts (LLVM issue 95611). x must be in [0, 1). */
__attribute__((noinline)) static void histogram_split(int n, const double *restrict x,
                                                      double *restrict h)
{
    int bin[BLOCK];
    for (int start = 0; start < n; start += BLOCK) {
        int len = n - start < BLOCK ? n - start : BLOCK;
#pragma omp simd
        for (int k = 0; k < len; k++)
            bin[k] = (int)(x[start + k] * x[start + k] * (double)BINS);
        for (int k = 0; k < len; k++)
            h[bin[k]] += 1.0;
    }
}

/* Read after write at distance 4: up to 4 iterations may run together. A bare "omp simd" allows
 * longer vectors and wrong results. */
__attribute__((noinline)) static void recurrence(int n, double *restrict a, const double *restrict b)
{
#pragma omp simd safelen(4)
    for (int i = 4; i < n; i++)
        a[i] = 0.5 * a[i - 4] + b[i];
}

/* Read after write at a distance known only at run time. No compiler can see that the bare pragma
 * is wrong for a small lag. Correct: "lag" iterations at a time are independent of each other.
 * lag must be at least 1. */
__attribute__((noinline)) static void lagged(int n, int lag, double *restrict a,
                                             const double *restrict b)
{
    assert(lag > 0);
#ifdef FALSE_PROMISE
#pragma omp simd
    for (int i = lag; i < n; i++)
        a[i] = 0.5 * a[i - lag] + b[i];
#else
    for (int start = lag; start < n; start += lag) {
        int end = start + lag < n ? start + lag : n;
#pragma omp simd
        for (int i = start; i < end; i++)
            a[i] = 0.5 * a[i - lag] + b[i];
    }
#endif
}

/* Write after read: a[i + 1] is read before a later iteration overwrites it. Vector code loads
 * before it stores, so the loop is legal without safelen or a second array. */
__attribute__((noinline)) static void smooth(int n, double *a)
{
#pragma omp simd
    for (int i = 0; i < n - 1; i++)
        a[i] = 0.5 * (a[i] + a[i + 1]);
}

static int same(const char *name, const double *got, const double *want, int n)
{
    for (int i = 0; i < n; i++)
        if (got[i] != want[i]) {
            fprintf(stderr, "FAIL: %s: element %d is %g, expected %g\n", name, i, got[i], want[i]);
            return 0;
        }
    printf("%s: ok\n", name);
    return 1;
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc > 1) {
        fprintf(stderr, "usage: dependence (no arguments)\n");
        return 2;
    }
    int cpu_ok = 1;
#if defined(__x86_64__) && defined(__AVX2__)
    cpu_ok = __builtin_cpu_supports("avx2") != 0;
#endif
#if defined(__x86_64__) && defined(__AVX512F__)
    cpu_ok = cpu_ok && __builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512vl");
#endif
    if (!cpu_ok) {
        fprintf(stderr, "this CPU lacks the instructions of this build; rebuild with another ISA\n");
        return 4;
    }
    static int bin[N];
    static double x[N], b[N], a[N], ref[N];
    double h[BINS] = {0.0}, h2[BINS] = {0.0}, hs[BINS] = {0.0}, hs2[BINS] = {0.0};
    int ok = 1;

    /* Runs of equal bins, so neighboring lanes collide. */
    for (int i = 0; i < N; i++) {
        bin[i] = i / 3 % BINS;
        x[i] = (i * 37 % 1000) / 1000.0;
        b[i] = 1.0 + i % 11;
    }
    for (volatile int i = 0; i < N; i++) { /* volatile: stays serial */
        hs[bin[i]] += 1.0;
        hs2[(int)(x[i] * x[i] * (double)BINS)] += 1.0;
    }
    histogram(N, bin, h);
    ok &= same("histogram", h, hs, BINS);
    histogram_split(N, x, h2);
    ok &= same("split histogram", h2, hs2, BINS);

    memcpy(a, b, sizeof a);
    memcpy(ref, b, sizeof ref);
    for (volatile int i = 4; i < N; i++)
        ref[i] = 0.5 * ref[i - 4] + b[i];
    recurrence(N, a, b);
    ok &= same("recurrence with safelen(4)", a, ref, N);

    static const int lags[] = {1, 3, 64};
    for (int k = 0; k < 3; k++) {
        memcpy(a, b, sizeof a);
        memcpy(ref, b, sizeof ref);
        for (volatile int i = lags[k]; i < N; i++)
            ref[i] = 0.5 * ref[i - lags[k]] + b[i];
        lagged(N, lags[k], a, b);
        ok &= same("recurrence with a run-time lag", a, ref, N);
    }

    memcpy(a, b, sizeof a);
    memcpy(ref, b, sizeof ref);
    for (volatile int i = 0; i < N - 1; i++)
        ref[i] = 0.5 * (ref[i] + ref[i + 1]);
    smooth(N, a);
    ok &= same("smoothing in place", a, ref, N);
    return ok ? 0 : 1;
}
