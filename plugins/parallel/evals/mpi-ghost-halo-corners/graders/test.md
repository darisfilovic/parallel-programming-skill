---
type: llm
weight: 2
---

PASS only if the answer proposes to fill the real cells with a value that identifies the global
cell (for example the global index), exchange, and compare every ghost cell with the expected
value, or to compare a run on several ranks with a run on one rank cell by cell. The test must use
a halo of at least 2 and include the corner cells.
