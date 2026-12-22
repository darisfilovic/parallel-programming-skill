/* Vectorized compensated sums with run-time selection of the instruction set. */
#ifndef SIMD_SUM_H
#define SIMD_SUM_H

#include <stddef.h>

#if defined(__FAST_MATH__) || defined(__ASSOCIATIVE_MATH__)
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

/* All versions, best first. *count receives the length. */
const sum_version *sum_versions(size_t *count);

#endif
