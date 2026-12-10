---
type: llm
weight: 2
---

PASS only if the answer states both of these:

- Callgrind makes the program many times slower than a native run (tens of times or more);
- Valgrind runs only one thread at a time, so the 32 OpenMP threads are serialized.

The answer does not need to explain why Callgrind is slow, or what serialization does to the
threaded behavior. FAIL if it gives a wrong cause for the slowdown, for example the `-O3`
optimization level, debug symbols, or writing the output file.
