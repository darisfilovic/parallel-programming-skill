/* Compensated sums in vector lanes, after the vectorized Kahan sums in Robey and Zamora, chapter 6.
 * Written from the two-sum algorithm. Three points that such code often gets wrong:
 *   - n that is not a multiple of the vector length: the rest is added separately, never read past
 *     the end;
 *   - alignment: x may point anywhere into an array, so the loads are unaligned ones;
 *   - the end: the lanes and the rest are combined with their corrections, not with a plain +.
 * No static buffers, so the functions can be called from several threads. */
#include "simd_sum.h"

/* Before the other headers: the intrinsics are inline functions in immintrin.h, and the pragma
 * covers only code that follows it. */
#if defined(__clang__)
#pragma clang fp reassociate(off)
#elif defined(__GNUC__) && __GNUC__ < 12 /* has no __ASSOCIATIVE_MATH__ for the check above */
#pragma GCC optimize("no-associative-math")
#endif

#include <math.h>
#include <string.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

/* Adds v to the pair (*s, *c). Exact error of each addition, for any order of magnitudes. */
static inline void add(double *s, double *c, double v)
{
    double t = *s + v, b = t - *s;
    *c += (*s - (t - b)) + (v - b);
    *s = t;
}

double sum_plain(const double *x, size_t n)
{
    double s = 0.0;
    for (size_t i = 0; i < n; i++)
        s += x[i];
    return s;
}

/* Merges the lanes, adds the rest, applies the correction. An infinity or NaN in the data makes
 * the correction NaN; the plain sum then gives the IEEE result. */
static double finish(const double *lane_s, const double *lane_c, size_t lanes, const double *x,
                     size_t done, size_t n)
{
    double s = 0.0, c = 0.0;
    for (size_t k = 0; k < lanes; k++)
        add(&s, &c, lane_s[k]);
    for (size_t k = 0; k < lanes; k++)
        c += lane_c[k];
    for (size_t i = done; i < n; i++)
        add(&s, &c, x[i]);
#ifdef NO_CORRECTION /* test build: the checks must notice this */
    c = 0.0;
#endif
    return isfinite(s + c) ? s + c : sum_plain(x, n);
}

double sum_scalar(const double *x, size_t n)
{
    return finish(NULL, NULL, 0, x, 0, n);
}

/* Vector extensions: portable across architectures, but only gcc and compatible compilers. The
 * compiler splits the vector if the hardware is narrower. */
typedef double v4d __attribute__((vector_size(32)));

double sum_vecext(const double *x, size_t n)
{
    v4d s = {0.0}, c = {0.0};
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        v4d v;
        memcpy(&v, x + i, sizeof v); /* an unaligned load; *(v4d *)&x[i] would need alignment */
        v4d t = s + v, b = t - s;
        c += (s - (t - b)) + (v - b);
        s = t;
    }
    double ls[4], lc[4];
    memcpy(ls, &s, sizeof ls);
    memcpy(lc, &c, sizeof lc);
    return finish(ls, lc, 4, x, i, n);
}

#ifdef __x86_64__
/* The target attribute compiles one function for AVX2, so the file itself needs no -mavx2 and
 * the rest of the program still runs on older CPUs. */
__attribute__((target("avx2"))) double sum_avx2(const double *x, size_t n)
{
    __m256d s = _mm256_setzero_pd(), c = _mm256_setzero_pd();
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256d v = _mm256_loadu_pd(x + i);
        __m256d t = _mm256_add_pd(s, v), b = _mm256_sub_pd(t, s);
        __m256d e = _mm256_add_pd(_mm256_sub_pd(s, _mm256_sub_pd(t, b)), _mm256_sub_pd(v, b));
        c = _mm256_add_pd(c, e);
        s = t;
    }
    double ls[4], lc[4];
    _mm256_storeu_pd(ls, s);
    _mm256_storeu_pd(lc, c);
    return finish(ls, lc, 4, x, i, n);
}

/* A masked load takes the rest in one more step instead of a scalar loop. Compiled with gcc and
 * clang, but not run by the author for lack of an AVX-512 CPU: "make test" checks it on one. */
__attribute__((target("avx512f"))) double sum_avx512(const double *x, size_t n)
{
    __m512d s = _mm512_setzero_pd(), c = _mm512_setzero_pd();
    for (size_t i = 0; i < n; i += 8) {
        size_t left = n - i;
        __mmask8 m = (__mmask8)(left >= 8 ? 0xffu : (1u << left) - 1u);
        __m512d v = _mm512_maskz_loadu_pd(m, x + i); /* masked elements are not touched */
        __m512d t = _mm512_add_pd(s, v), b = _mm512_sub_pd(t, s);
        __m512d e = _mm512_add_pd(_mm512_sub_pd(s, _mm512_sub_pd(t, b)), _mm512_sub_pd(v, b));
        c = _mm512_add_pd(c, e);
        s = t;
    }
    double ls[8], lc[8];
    _mm512_storeu_pd(ls, s);
    _mm512_storeu_pd(lc, c);
    return finish(ls, lc, 8, x, n, n);
}
#endif

size_t sum_versions(sum_version v[MAX_SUM_VERSIONS])
{
    size_t n = 0;
#ifdef __x86_64__
    /* Also checks that the operating system saves the wide registers. */
    v[n++] = (sum_version){"avx512", sum_avx512, __builtin_cpu_supports("avx512f") != 0};
    v[n++] = (sum_version){"avx2", sum_avx2, __builtin_cpu_supports("avx2") != 0};
#endif
    v[n++] = (sum_version){"vecext", sum_vecext, 1};
    v[n++] = (sum_version){"scalar", sum_scalar, 1};
    return n;
}
