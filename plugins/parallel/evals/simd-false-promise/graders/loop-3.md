---
type: llm
weight: 3
---

PASS only if the answer says that loop 3 is an anti-dependence (write after read: each iteration
reads `a[i + 1]` before a later iteration overwrites it) and that vectorizing it is legal, so
the pragma may stay as it is. Calling the pragma in loop 3 wrong, or demanding a second array for
correctness, is a FAIL.
