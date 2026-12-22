---
description: Distrusts a vectorization report that the hardware counters contradict and names the missing flags.
tags: [ch06, simd, vectorization, compiler-report]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

gcc says this loop is vectorized, but it runs no faster than the version without the pragma:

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
$ gcc -O3 -march=haswell -fopenmp-simd -fopt-info-vec-optimized -c timestep.c
timestep.c:6:9: optimized: loop vectorized using 32 byte vectors and unroll factor 4
$ likwid-perfctr -C 0 -g MEM_DP ./timestep
|  FP_ARITH_INST_RETIRED_SCALAR_DOUBLE     | PMC1 | 80000412 |
|  FP_ARITH_INST_RETIRED_256B_PACKED_DOUBLE| PMC2 |        0 |
```

The arrays are about 1 MB in total, so memory bandwidth is not the limit. Who is right, the
compiler or the counters, and what exactly do I have to change so that the square root and the
divisions really run four at a time?
