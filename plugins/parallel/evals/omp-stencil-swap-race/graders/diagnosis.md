---
type: llm
weight: 3
---

PASS only if the answer says that `x` and `xnew` are shared and thread 0 swaps them without any
synchronization after the swap, so other threads can start the next iteration with the old
pointers (the implicit barrier of `omp for` comes before the swap and does not help). Blaming only
false sharing, the reads of neighbor cells, or a missing `private(i)` is a FAIL.
