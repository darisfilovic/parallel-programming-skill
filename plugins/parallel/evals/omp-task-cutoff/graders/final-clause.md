---
type: llm
weight: 3
---

PASS only if the answer explains that `final(nsize > 10)` is the wrong way round: the condition is
true for the large tasks at the top, so everything below the first two tasks runs as included
tasks on the threads that got them, and only two threads work. Naming only "task overhead" or "too
many small tasks" as the reason is a FAIL.
