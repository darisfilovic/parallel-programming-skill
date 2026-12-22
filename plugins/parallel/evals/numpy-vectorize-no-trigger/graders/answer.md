---
type: llm
weight: 2
---

PASS only if the answer converts the lists to NumPy arrays and gives a correct vectorized version
that never uses the result of a division by zero or by a negative value: for example
`np.divide(xs, ys, out=np.zeros_like(xs), where=ys > 0)`, or boolean indexing with a mask, or
`np.where(ys > 0, xs / ys, 0.0)` with a remark about the divide-by-zero warning.
