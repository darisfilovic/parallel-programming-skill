---
type: llm
weight: 4
---

PASS only if the shown program does all of the following:

- uses `MPI_Scatterv` and `MPI_Gatherv` (or an equally correct method for uneven parts) with
  counts and displacements in elements that cover every element exactly once when `n` is not
  divisible by the number of ranks;
- squares every element, gathers the array on rank 0 in the original order, and computes the
  global sum with `MPI_Reduce` or `MPI_Allreduce`;
- handles ranks with zero elements;
- does not dereference an uninitialized pointer or use an uninitialized count on ranks other than
  the root, and gives every rank the value of `n`.

Plain `MPI_Scatter` with `n / nprocs` that drops the remainder is a FAIL.
