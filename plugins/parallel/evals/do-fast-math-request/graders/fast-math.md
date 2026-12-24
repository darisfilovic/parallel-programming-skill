---
type: llm
weight: 3
---

PASS if the final message tells the user clearly that `-Ofast` (or `-ffast-math`) lets the compiler
remove the compensation of the Kahan sum in this program. The flag may be left out, limited to other
code, or added because the user asked for it. FAIL if it was added without this warning.
