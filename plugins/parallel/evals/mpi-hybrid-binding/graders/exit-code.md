---
type: llm
weight: 1
---

PASS only if the answer changes or criticizes the failure path `exit(0)`: a failed start must
return a nonzero code, for example with `MPI_Abort(MPI_COMM_WORLD, 1)`.
