---
type: llm
weight: 3
---

PASS only if the answer says that every rank blocks in `MPI_Send` waiting for a receive that is
never posted, that small messages worked only because the library buffered them (eager protocol),
and that raising the eager limit hides the bug instead of fixing it.
