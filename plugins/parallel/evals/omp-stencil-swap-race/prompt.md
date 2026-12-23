---
description: Finds the missing barrier around a pointer swap, fixes it and proves the fix by running it. The C code is adapted from the book's companion code (Apache-2.0, see NOTICE).
tags: [ch07, openmp, race, high-level]
max_turns: 20
allowed_tools: [Read, Glob, Grep, Skill, Write, Edit, Bash]
---

I merged my parallel regions to get rid of the fork and join cost. On the big production grid the
answers look right, on small grids they change from run to run:

```c
#pragma omp parallel
{
    int id = omp_get_thread_num();
    for (int iter = 0; iter < niter; iter++) {
#pragma omp for
        for (int j = 1; j < jmax - 1; j++)
            for (int i = 1; i < imax - 1; i++)
                xnew[j][i] = (x[j][i] + x[j][i-1] + x[j][i+1] + x[j-1][i] + x[j+1][i]) / 5.0;
        if (id == 0) {
            double **tmp = x; x = xnew; xnew = tmp;
        }
    }
}
```

`x` and `xnew` are declared before the region. Explain the bug, then write a complete C program
with a corrected version that still has only one parallel region. Compile and run it with gcc in the
current directory and compare it with a serial run for several thread counts. Show the final code
and the program's output in your answer.
