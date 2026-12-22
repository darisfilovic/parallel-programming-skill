---
type: llm
weight: 3
---

PASS only if the answer recommends computing the interval index directly from the equal spacing,
like `i = (int)((x - x0) / dx)` or with a precomputed inverse, constant time and without a search
loop, and its code clamps or checks the index so that a value at or beyond the ends of the axis
cannot read outside the table (`i` at most n - 2, at least 0).
