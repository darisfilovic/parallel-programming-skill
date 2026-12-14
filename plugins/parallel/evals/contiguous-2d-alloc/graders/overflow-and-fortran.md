---
type: llm
weight: 2
---

PASS only if the answer does both:

- points out that `nx * ny` (and the byte count) can overflow `int` for 60000 x 60000
  (3.6e9 elements) and computes sizes in `size_t` (or another 64-bit type), checks the
  allocation for NULL, and notes that a count above `INT_MAX` does not fit the `int` count of
  `MPI_Send` (split the message, use a derived datatype, or the MPI-4 large-count
  `MPI_Send_c`);
- explains the Fortran side: Fortran is column major, so the C block `u[j][i]` (row major, `i`
  fastest) matches Fortran `u(nx, ny)` with the first index fastest, and the routine receives
  the pointer to the first element (through `bind(c)` / `iso_c_binding` or the compiler's
  calling convention, with `nx`, `ny` passed by reference or `value`).
