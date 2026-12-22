---
type: llm
weight: 2
---

PASS only if the answer names what clang needs for the loop as written: permission to ignore NaN
(`-ffinite-math-only` or `-fno-honor-nans`) and signed zeros (`-fno-signed-zeros`), and says what
is given up: NaN checks and NaN handling are no longer reliable in code built with the first flag.
