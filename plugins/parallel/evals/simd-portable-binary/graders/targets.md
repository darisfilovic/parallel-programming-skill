---
type: llm
weight: 3
---

PASS only if the answer says that the target `"avx2"` does not include FMA, so the AVX2 clone
gets no fused multiply-add, and gives a fix: use architecture levels such as
`"arch=x86-64-v3"` and `"arch=x86-64-v4"` (or `"arch=haswell"` and similar), or another way that
turns on both AVX2 and FMA for the AVX2 version.
