---
type: llm
weight: 2
---

PASS only if the answer says that the operation ignores `*len` and therefore handles only the first
element when the count is above 1 (or when an implementation passes more than one element), and the
corrected operation loops over `*len`.
