---
type: llm
weight: 3
---

PASS only if the answer says all of these:

- MPI calls from several threads at once need `MPI_THREAD_MULTIPLE`; with `FUNNELED` only the main
  thread may call MPI (so request MULTIPLE, or move the communication to the main thread);
- if the communication moves to the main thread, it does not depend on the order of the neighbors
  (for example `MPI_Irecv`, `MPI_Isend`, `MPI_Waitall`). A plain serial loop of `MPI_Sendrecv`
  over the neighbors can deadlock and is a FAIL, unless the answer explains why its order is safe;
- the check must be `provided < required`, because a library may return a higher level.
