---
description: Ships one binary for AVX2 and AVX-512 nodes and finds why the multiversioned kernel is slow.
tags: [ch06, simd, multiversioning, portability]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our cluster has AVX2 nodes and AVX-512 nodes, and we ship one binary. With `-march=native` built
on the newest node, the jobs died with "Illegal instruction" on the older ones. So now we build
with plain `gcc -O3` and use this in `kernel.c`:

```c
double flux(double u, double c);   /* defined in physics.c */

__attribute__((target_clones("default", "avx2", "avx512f")))
void update(int n, double *restrict q, const double *restrict u, const double *restrict c)
{
    for (int i = 0; i < n; i++)
        q[i] = q[i] * u[i] + flux(u[i], c[i]);
}
```

It runs everywhere, but it is much slower than the old `-march=native` build on both kinds of
nodes: `perf` never shows a packed instruction, and on the AVX2 nodes no FMA either. Why, and what
should we change so that one binary is fast on both?

One more thing: the AVX-512 nodes are Sapphire Rapids. There, the old `-march=native` build used
only `ymm` registers in its loops, while a test loop with `target_clones("default", "avx512f")`
uses `zmm`. Is one of them broken?
