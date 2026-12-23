---
description: Repairs a recursive OpenMP task sum whose final clause is inverted and which loses elements. The C code is adapted from the book's companion code (Apache-2.0, see NOTICE).
tags: [ch07, openmp, tasks]
max_turns: 20
allowed_tools: [Read, Glob, Grep, Skill, Write, Edit, Bash]
---

I copied this task-based pairwise sum from a textbook. It does not get faster beyond two threads,
no matter how many cores I give it:

```c
double sub(double *restrict var, long nstart, long nend)
{
    long nsize = nend - nstart;
    long nmid = nsize / 2;
    double x, y;
    if (nsize == 1) return var[nstart];
#pragma omp task shared(x) mergeable final(nsize > 10)
    x = sub(var, nstart, nstart + nmid);
#pragma omp task shared(y) mergeable final(nsize > 10)
    y = sub(var, nend - nmid, nend);
#pragma omp taskwait
    return x + y;
}

double pairwise(double *restrict var, long n)
{
    double sum;
#pragma omp parallel
#pragma omp masked
    sum = sub(var, 0, n);
    return sum;
}
```

Explain why, then write a corrected complete C program, compile and run it with gcc in the current
directory, and check it. Show the final code and the output of your test run in your answer.
