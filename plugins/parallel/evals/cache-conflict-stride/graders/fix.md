---
type: llm
weight: 2
---

PASS only if the answer gives both fixes:

- the best fix is to traverse memory contiguously: interchange the loops (row outer, column
  inner, accumulating into `colsum[j]`) or block the loops, so every cache line is used fully;
- if the column-wise access must stay, pad the leading dimension to a value that is not a power
  of two (for example 4096 + 8 doubles, one cache line more) and index with that stride.
