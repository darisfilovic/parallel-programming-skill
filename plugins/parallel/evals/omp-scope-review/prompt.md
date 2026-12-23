---
description: Finds four data-sharing bugs in a C routine that is called from a parallel region.
tags: [ch07, openmp, scope, race]
max_turns: 10
allowed_tools: [Read, Glob, Grep, Skill]
---

This C function gives wrong results as soon as I use more than one thread. Please list every bug
that has to do with which variables are shared or private, and give me a corrected version:

```c
double smooth(int nj, int ni, double a[nj][ni], double b[nj][ni])
{
    int i, j;
    double left, scale = 0.5, last = 0.0, sum = 0.0;
    static double row[4096];               /* ni <= 4096 */

#pragma omp parallel for private(scale, last)
    for (j = 0; j < nj; j++) {
        for (i = 0; i < ni; i++)
            row[i] = a[j][i];
        for (i = 1; i < ni; i++) {
            left = row[i - 1];
            b[j][i] = scale * (left + row[i]);
        }
        last = b[j][ni - 1];
#pragma omp atomic
        sum += last;
    }
    return sum + last;                     /* last = value of the final row */
}
```
