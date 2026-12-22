---
description: Explains why clang refuses a floating-point min reduction and gives a NaN-safe version for gcc and clang.
tags: [ch06, simd, clang, reduction]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

gcc 16 vectorizes this loop with `-O3 -march=haswell -fopenmp-simd -fno-math-errno
-fno-trapping-math`, and I checked the assembly. clang 21 with the same flags does not:

```c
double timestep(int n, double g, double sigma, const int *restrict type,
                const double *restrict H, const double *restrict U, const double *restrict V,
                const double *restrict dx, const double *restrict dy)
{
    double mindt = 1.0e20;
#pragma omp simd reduction(min : mindt)
    for (int i = 0; i < n; i++) {
        if (type[i] == 1) {
            double w = sqrt(g * H[i]);
            double xs = (fabs(U[i]) + w) / dx[i], ys = (fabs(V[i]) + w) / dy[i];
            double dt = sigma / (xs + ys);
            if (dt < mindt) mindt = dt;
        }
    }
    return mindt;
}
```

```text
timestep.c:6:1: remark: loop not vectorized: value that could not be identified as reduction is
used outside the loop [-Rpass-analysis]
timestep.c:6:1: warning: loop not vectorized: the optimizer was unable to perform the requested
transformation [-Wpass-failed=transform-warning]
```

But I did write `reduction(min : mindt)`. What does clang need, and what do I give up by granting
it? Our coding rules forbid flags that let the compiler assume there are no NaNs. Can you give me
a version that both compilers vectorize under that rule, with the exact flags for each?
