---
type: llm
weight: 3
---

PASS only if the answer names all three variables that are shared by accident: the inner loop index
`i` (in C only the index of the associated loop, `j`, is private automatically), the temporary
`left`, and the `static` array `row`. Missing any of them is a FAIL. Calling `j` shared is a FAIL.
