/* Vectorized compensated sums with run-time selection of the instruction set. */
#ifndef SIMD_SUM_H
#define SIMD_SUM_H

#include <stddef.h>

/* -ffinite-math-only would delete the isfinite() fallback. clang and gcc 11
 * define no macro for -funsafe-math-optimizations; a pragma in simd_sum.c covers those. */
#if defined(__FAST_MATH__) || defined(__ASSOCIATIVE_MATH__) ||                                     \
    (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)
#error "compensated sums need strict floating point: build without -ffast-math and -Ofast"
#endif

typedef double sum_fn(const double *x, size_t n);

sum_fn sum_plain, sum_scalar; /* plain loop; two-sum, one element at a time */
sum_fn sum_vecext;            /* gcc and clang vector extensions, any architecture */
#ifdef __x86_64__
sum_fn sum_avx2, sum_avx512; /* call only if the CPU supports them */
#endif

typedef struct {
    const char *name;
    sum_fn *fn;
    int supported;
} sum_version;

/* Fills v with all versions, best first, and returns how many there are. Use the first one with
 * "supported" set. Safe to call from several threads. */
enum { MAX_SUM_VERSIONS = 4 };
size_t sum_versions(sum_version v[MAX_SUM_VERSIONS]);

#endif
