---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- identifies cache conflict misses (or cache thrashing / set aliasing) as the cause: with
  n = 4096 the inner loop strides by 4096 x 8 = 32 KiB, a multiple of the size that maps
  addresses to cache sets, so all the rows touched map to the same few sets;
- explains that the cache is set associative with only a few ways (for example 8 or 12 in L1,
  more in L2), so the cache lines loaded for column j are evicted before column j + 1 could
  reuse them, and almost every access misses; with n = 4000 the rows spread over many sets and
  the neighbouring columns hit in cache;
- does not blame the 5 percent larger size, the slower arithmetic, or branch prediction.
