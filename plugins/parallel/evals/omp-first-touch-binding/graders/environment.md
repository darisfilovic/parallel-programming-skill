---
type: llm
weight: 3
---

PASS only if the answer says that `OMP_CPU_BIND` is not an OpenMP environment variable and has no
effect, and replaces it with `OMP_PROC_BIND` (for example `spread`, `close` or `true`), normally
together with `OMP_PLACES=cores`. Silently using `OMP_PROC_BIND` without saying that the old name is
wrong is a FAIL.
