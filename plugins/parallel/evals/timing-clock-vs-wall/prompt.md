---
description: Diagnoses why clock() shows no OpenMP speedup and replaces it with a monotonic wall-clock timer.
tags: [ch02, timing, openmp]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I added OpenMP to this loop, but the printed time goes up with more threads: about 0.03 s with
`OMP_NUM_THREADS=1` and 0.07 s with 8. I build with `gcc -O2 -fopenmp`. Is OpenMP making it
slower? How should I time it?

```c
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 50000000L

int main(void) {
    double *a = malloc(N * sizeof *a);
    if (!a) return 1;
    for (long i = 0; i < N; i++) a[i] = 1.0 / (double)(i + 1);

    clock_t t0 = clock();
    double s = 0.0;
    #pragma omp parallel for reduction(+:s)
    for (long i = 0; i < N; i++) s += a[i] * a[i];
    clock_t t1 = clock();

    printf("sum %.6f, time %.4f s\n", s, (double)(t1 - t0) / CLOCKS_PER_SEC);
    free(a);
    return 0;
}
```
