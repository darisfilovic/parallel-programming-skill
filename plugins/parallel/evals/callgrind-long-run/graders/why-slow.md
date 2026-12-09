---
type: llm
weight: 2
---

PASS only if the answer explains both of these:

- Callgrind runs the program on a simulated CPU, so it is many times slower than a native run
  (tens of times or more);
- Valgrind runs only one thread at a time, so the 32 OpenMP threads are serialized, which
  multiplies the slowdown and distorts the threaded behavior.
