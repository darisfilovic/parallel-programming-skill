---
description: Builds a roofline from peak FLOP rate and bandwidth, classifies a triad loop as memory bound and rejects a compute-side optimization.
tags: [ch03, roofline, performance-model]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our compute node has one CPU with 32 cores at 2.5 GHz all-core. Each core has two 512-bit FMA
units. Memory is 8 channels of DDR5-4800. A STREAM-style triad benchmark measured 240 GB/s on
all cores.

The hot loop of our code, run on all cores with OpenMP, is:

```c
for (long i = 0; i < n; i++)
    a[i] = b[i] + s * c[i];   /* double, n = 1e9 */
```

What are the theoretical double-precision peak, the theoretical memory bandwidth and the machine
balance? Where does this loop sit on a roofline and what FLOP rate can it reach at most? A
colleague wants to rewrite it with AVX-512 intrinsics and more FMAs to get closer to peak. Is
that worth it?
