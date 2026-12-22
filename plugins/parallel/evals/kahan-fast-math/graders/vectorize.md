---
type: llm
weight: 2
---

PASS only if the answer explains how to keep vector speed with strict floating-point semantics:
several independent Kahan or two-sum accumulators (one sum and one correction per vector lane or
per unrolled copy, written with intrinsics, vector types, or fixed-size lane arrays that the
compiler can vectorize), combined at the end with compensation or in another accurate way.
Saying only that `-O3` vectorizes the loop as written is a FAIL: a strict compiler cannot
vectorize that dependent loop.
