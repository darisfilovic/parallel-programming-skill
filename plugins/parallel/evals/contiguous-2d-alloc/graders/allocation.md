---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- allocates all `nx * ny` values as one contiguous block: either one block for the data plus a
  row-pointer array pointing into it (or both in a single allocation), a pointer to a
  variable-length array such as `double (*u)[nx] = malloc(sizeof(double[ny][nx]))`, or a flat
  1D array indexed `u[j * nx + i]`;
- frees it with as many `free` calls as there were allocations (for example `free(u[0]);
  free(u);`, or one `free`), not one per row;
- passes the start of the data block (`u[0]`, `&u[0][0]` or the flat pointer, not the
  row-pointer array `u` itself when `u` is `double **`) with a count of `nx * ny` to `MPI_Send`
  (with `MPI_DOUBLE`) and to `fwrite`.
