---
description: Replaces a row-by-row double** allocation with one contiguous block so the matrix can be sent, written and passed to Fortran in one call.
tags: [ch04, data-layout, memory]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our C solver allocates its grid like this:

```c
double **u = malloc(ny * sizeof(double *));
for (int j = 0; j < ny; j++)
    u[j] = malloc(nx * sizeof(double));
/* ... compute with u[j][i] ... */
```

`nx` and `ny` are `int` read from the input file and can each be up to 60000. Now we need to send
the whole grid to another rank with a single `MPI_Send`, write it with one `fwrite`, and pass it
to a Fortran routine `smooth(u, nx, ny)` that declares `real(8) :: u(nx, ny)`. Today every one of
these needs a loop over rows. How should we allocate and free the grid instead, and what exactly
do we pass to `MPI_Send`, `fwrite` and the Fortran routine?
