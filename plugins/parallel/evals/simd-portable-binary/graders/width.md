---
type: llm
weight: 3
---

PASS only if the answer does both:

- says neither build is broken: with `-march=native` on Sapphire Rapids, gcc's tuning for that CPU
  prefers 256-bit vectors, while the clone is compiled with generic tuning, which has no such
  preference;
- says the width can be set with `-mprefer-vector-width=512` (or 256) and that the better choice
  must be measured, because 512-bit vectors are not always faster.
