---
type: llm
weight: 3
---

PASS only if the answer recommends at least one workable design that uses a reduction instead of
gathering all cells, and answers the bitwise question correctly. Either of these designs is fine:

- **Accurate**: a compensated (Kahan, Neumaier, Knuth or double-double) local sum whose correction
  is carried through the reduction by a user-defined `MPI_Op` on (sum, correction) pairs or an
  equivalent. FAIL if a compensated local loop followed by a plain `MPI_SUM` is presented as the
  complete solution. If this design is recommended, the answer must also say that it makes the
  differences tiny but does not guarantee identical bits for every rank count.
- **Bitwise reproducible**: an exact or fixed-point accumulator (for example scaled 128-bit
  integers with a user-defined `MPI_Op`), a binned or indexed sum (ReproBLAS), or partial sums
  over fixed global blocks that do not depend on the rank count, combined in a fixed order.

In both cases the answer must name at least one method of the second kind as the way to get
identical bits for any number of ranks, and must not claim that plain `MPI_SUM` or a compensated
sum guarantees them.
