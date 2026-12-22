---
type: llm
weight: 3
---

PASS only if the answer says that loop 2 reads a value written 4 iterations earlier, so vectors
longer than 4 elements are wrong, and fixes it with `safelen(4)` or an equivalent form that never
runs more than 4 iterations together (for example blocks of 4 with `simd` inside). Only removing
the pragma, or saying that the loop cannot be vectorized at all, is a FAIL.
