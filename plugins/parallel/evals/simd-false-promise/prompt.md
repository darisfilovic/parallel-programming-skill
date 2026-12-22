---
description: Finds loops whose dependence makes omp simd wrong and fixes each one correctly.
tags: [ch06, simd, openmp, dependence]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

A colleague sped up our code by putting `#pragma omp simd` on every hot loop. Since then the
results are wrong on some machines, although no compiler prints a warning. Please review these
four loops and tell me which pragmas are wrong and how to fix each loop so that it is still as
fast as possible:

```c
/* 1 */
#pragma omp simd
for (int i = 0; i < n; i++) hist[bin[i]] += 1.0;

/* 2 */
#pragma omp simd
for (int i = 4; i < n; i++) a[i] = 0.5 * a[i - 4] + b[i];

/* 3 */
#pragma omp simd
for (int i = 0; i < n - 1; i++) a[i] = 0.5 * (a[i] + a[i + 1]);

/* 4 */
double total = 0.0;
#pragma omp simd
for (int i = 0; i < n; i++) total += w[i] * x[i];
```
