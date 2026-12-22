---
description: Reviews a spatial perfect hash for AMR neighbours, finds the undersized allocation and models the memory cost. The C code is adapted from LANL PerfectHash (Apache-2.0, see NOTICE).
tags: [ch05, spatial-hash, amr, memory-correctness]
max_turns: 8
allowed_tools: [Read, Glob, Grep, Skill]
---

I replaced a k-D tree neighbour search in my cell-based AMR code (C) with a spatial hash. Cells
have a level (0 = coarse, levmx = finest) and i, j indices at their own level. It works for small
meshes but sometimes crashes in `malloc` or `free` later on:

```c
int *levtable = (int *)malloc(levmx + 1);
for (int lev = 0; lev < levmx + 1; lev++) levtable[lev] = (int)pow(2, lev);
int imax = mesh_size * levtable[levmx], jmax = imax;
int *hash = malloc(imax * jmax * sizeof(int));

for (int ic = 0; ic < ncells; ic++) {
    int m = levtable[levmx - level[ic]];
    for (int jj = j[ic] * m; jj < (j[ic] + 1) * m; jj++)
        for (int ii = i[ic] * m; ii < (i[ic] + 1) * m; ii++)
            hash[jj * imax + ii] = ic;
}
for (int ic = 0; ic < ncells; ic++) {
    int m = levtable[levmx - level[ic]];
    right[ic] = hash[j[ic] * m * imax + MIN((i[ic] + 1) * m, imax - 1)];
}
```

1. What is the bug?
2. What is the complexity, and can both loops run in parallel with OpenMP or on a GPU?
3. We want mesh_size = 1024 and levmx = 8 with about 20 million cells. Will this still work? What
   should we change?
