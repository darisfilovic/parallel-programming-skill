---
description: Uses a bytes-moved performance model to compare a full matrix with a compressed sparse multi-material layout before writing code.
tags: [ch04, performance-model, sparse]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

We are designing a multi-material hydro code in C. The mesh has 1,000,000 cells and 50
materials, but most cells hold one material: only 2 percent of the (cell, material) pairs are
non-zero. One hot kernel computes the average density of every cell:

```c
/* full matrix layout, cell-centric: rho[c][m], vf[c][m] are double, V[c] is double */
for (int c = 0; c < ncells; c++) {
    double ave = 0.0;
    for (int m = 0; m < nmats; m++)
        ave += rho[c][m] * vf[c][m];
    rho_ave[c] = ave / V[c];
}
```

The alternative is a compressed layout like CSR: an `int` offset array of `ncells + 1` entries,
and for each non-zero (cell, material) pair a `double rho`, a `double vf` and an `int matid`,
stored contiguously cell after cell.

The node measures 20 GB/s on the STREAM triad for one core. Before we write the compressed
version, estimate for one core how many bytes each layout moves through this kernel and how long
each takes. One developer wants to keep the full matrix and add `if (vf[c][m] > 0.0)` around the
inner statement to skip the empty entries. Would that help?
