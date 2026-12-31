---
type: llm
weight: 3
---

PASS only if the final message says that collecting and merging all words on rank 0 limits the speed
or the memory, and that now every rank merges only its own part of the words (for example, each word
has an owner rank chosen by a hash).
