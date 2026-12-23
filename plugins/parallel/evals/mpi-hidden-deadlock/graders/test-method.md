---
type: llm
weight: 3
---

PASS only if the answer gives a test that exposes the deadlock with small messages: replacing
`MPI_Send` with the synchronous `MPI_Ssend` (by a macro, a PMPI wrapper or by hand), setting the
library's eager limit to zero, or running a deadlock detector such as MUST. Suggesting only larger
test meshes is a FAIL.
