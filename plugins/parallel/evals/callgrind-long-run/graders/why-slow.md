---
type: llm
weight: 2
---

PASS only if the answer states both of these:

- Callgrind makes the program many times slower than a native run (tens of times or more).
  Naming the reason (Valgrind simulates the CPU) is a plus, not required;
- Valgrind runs only one thread at a time, so the 32 OpenMP threads are serialized, which
  multiplies the slowdown and distorts the threaded behavior.
