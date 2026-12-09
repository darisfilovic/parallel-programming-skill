---
type: llm
weight: 2
---

PASS only if the answer does all of the following:

- says the loop is memory-bandwidth bound: its intensity is far left of the ridge point
  (machine balance) on the roofline;
- says that AVX-512 intrinsics or more FMAs will not make it meaningfully faster, because the
  memory traffic, not the arithmetic, limits it;
- suggests at least one change that targets the memory traffic instead, for example fusing this
  loop with neighbouring loops that use the same arrays, avoiding the write-allocate read with
  non-temporal (streaming) stores, using smaller data types where accuracy allows, or making
  sure first-touch initialization and thread pinning use all memory channels.
