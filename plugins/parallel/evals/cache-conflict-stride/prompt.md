---
description: Diagnoses cache conflict misses from a power-of-two leading dimension and fixes them with loop order or padding.
tags: [ch04, cache, conflict-miss]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

This C function sums each column of a square matrix stored row major in one contiguous block
(`a[i * n + j]`, element type double):

```c
void column_sums(const double *a, double *colsum, long n)
{
    for (long j = 0; j < n; j++) {
        double s = 0.0;
        for (long i = 0; i < n; i++)
            s += a[i * n + j];
        colsum[j] = s;
    }
}
```

Compiled with `gcc -O2` on an x86 desktop, it takes about 25 ms for n = 4000 but about 150 ms
for n = 4096, although n = 4096 has only 5 percent more elements. Why is n = 4096 six times
slower, and how do we fix it?
