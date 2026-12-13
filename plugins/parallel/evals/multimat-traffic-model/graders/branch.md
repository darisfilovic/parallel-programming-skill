---
type: llm
weight: 2
---

PASS only if the answer says the `if (vf[c][m] > 0.0)` test does not make the full matrix
version fast: all of `vf` (400 MB) must still be read to evaluate the test, and with 50
contiguous materials per cell the skipped `rho` values mostly share cache lines with loaded
ones, so the bytes moved barely drop; the rarely taken branch adds branch mispredictions and can
block vectorization. It may say the branch can even make the kernel slower.
