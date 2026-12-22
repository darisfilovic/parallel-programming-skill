---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- recommends a compensated (Kahan, Neumaier, Knuth or double-double) local sum on each rank;
- carries the correction through the reduction: a user-defined `MPI_Op` on (sum, correction)
  pairs or an equivalent, not only a compensated local loop followed by a plain `MPI_SUM`
  presented as complete;
- states that compensated summation makes differences tiny but does not guarantee bitwise
  identical results for every rank count;
- names at least one method that does give bitwise identical results: a binned or indexed sum
  (ReproBLAS), an exact or fixed-point superaccumulator (long accumulator, ExBLAS, integer
  sums), or partial sums over fixed global blocks that do not depend on the rank count,
  combined in a fixed order.
