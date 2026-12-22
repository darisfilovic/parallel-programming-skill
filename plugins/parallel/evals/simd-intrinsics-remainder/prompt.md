---
description: Finds the overrun, alignment and accuracy bugs in an AVX2 compensated sum.
tags: [ch06, simd, intrinsics, memory-safety]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

This AVX2 sum returns slightly different and sometimes absurd values, and once it crashed. It is
called with sub-ranges of a larger `malloc`ed array, for example `vsum(x + first, count)`, and
from several OpenMP threads. Please review it and give me a corrected version:

```c
#include <immintrin.h>

static double lanes[4] __attribute__((aligned(64)));

double vsum(const double *restrict x, long n)
{
    __m256d s = _mm256_setzero_pd(), c = _mm256_setzero_pd();
    for (long i = 0; i < n; i += 4) {
        __m256d v = _mm256_load_pd(&x[i]);
        __m256d y = _mm256_sub_pd(v, c);
        __m256d t = _mm256_add_pd(s, y);
        c = _mm256_sub_pd(_mm256_sub_pd(t, s), y);
        s = t;
    }
    _mm256_store_pd(lanes, s);
    return lanes[0] + lanes[1] + lanes[2] + lanes[3];
}
```
