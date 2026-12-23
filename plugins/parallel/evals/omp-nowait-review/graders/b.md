---
type: llm
weight: 3
---

PASS only if the answer says that B is wrong because loop C reads `b[i - 1]` and `b[i + 1]`, which
another thread may not have written yet. Mentioning also the different iteration range is fine.
