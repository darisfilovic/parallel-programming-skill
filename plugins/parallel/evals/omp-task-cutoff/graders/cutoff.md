---
type: llm
weight: 2
---

PASS only if the corrected code stops creating tasks below a size of at least several hundred
elements (a serial base case or a `final`/`if` clause with the right direction), so that a leaf
does far more work than creating a task costs, and the program checks the result for at least one size
that is not a power of two. The answer must show the output of that run, or say plainly that the
program could not be built or run here (the eval sandbox can be read-only).
