---
type: llm
weight: 2
---

PASS only if the answer uses a thread pool (for example `concurrent.futures.ThreadPoolExecutor`)
or an async equivalent, and explains that `done += 1` is a read, an addition and a write, so another
thread can run in between and updates get lost.
