---
type: llm
focus: { source: file, path: hist.c }
---

PASS if this program reads the number of bins from an optional third argument, uses 64 when it is
absent, and allocates or sizes the counters for the requested number.
