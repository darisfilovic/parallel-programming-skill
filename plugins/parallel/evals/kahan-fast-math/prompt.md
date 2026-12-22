---
description: Recognizes that fast-math flags delete the Kahan correction and gives a safe build.
tags: [ch05, global-sum, floating-point]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I sum 100 million doubles of very different sizes in C and added Kahan summation because the
plain loop loses digits:

```c
double kahan(const double *x, long n)
{
    double s = 0.0, c = 0.0;
    for (long i = 0; i < n; i++) {
        double y = x[i] - c;
        double t = s + y;
        c = (t - s) - y;
        s = t;
    }
    return s;
}
```

I build with `gcc -Ofast -march=native`. The function returns exactly the same wrong value as
the plain loop and is just as fast. Did I get the algorithm wrong? How do I fix it without
giving up vectorization?
