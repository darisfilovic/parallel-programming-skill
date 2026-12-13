---
type: llm
weight: 1
---

PASS only if the answer explains when AoSoA helps or not here: AoSoA groups each field in
blocks of a vector length (for example 8 doubles) inside a structure, so this loop gets the same
contiguous, vectorizable `x` and `mass` blocks as SoA; it pays off mainly when other kernels use
all fields of a particle together (or for GPUs and portability), and it costs more complex
indexing. An answer that calls AoSoA necessary for this loop alone, or says it moves more
bytes than SoA here, FAILS.
