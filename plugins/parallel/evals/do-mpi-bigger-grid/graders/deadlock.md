---
type: llm
weight: 3
---

PASS only if the final message tells the user that the original exchange (every rank calls
`MPI_Send` first) can deadlock for large messages, because it only works while the library buffers
small ones, and that it was replaced by a safe exchange.
