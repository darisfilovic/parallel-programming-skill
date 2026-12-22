---
description: Parallelizes an order-preserving filter with count, exclusive scan and write.
tags: [ch05, prefix-sum, openmp]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

This C loop copies the particles that are still alive into a new array and must keep their order:

```c
long m = 0;
for (long i = 0; i < n; i++)
    if (alive[i])
        out[m++] = in[i];
```

n is about 200 million. With OpenMP I put `out[m++] = in[i]` in a `critical` section. The order
is now random and it is slower than the serial loop. How do I parallelize it properly? Show
the OpenMP code.
