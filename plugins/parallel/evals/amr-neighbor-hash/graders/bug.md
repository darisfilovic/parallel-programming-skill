---
type: llm
weight: 3
---

PASS only if the answer identifies the heap overflow in the first line: `malloc(levmx + 1)`
allocates bytes, not ints, so it must be `(levmx + 1) * sizeof(int)` (or `sizeof *levtable`).
