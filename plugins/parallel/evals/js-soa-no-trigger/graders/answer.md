---
type: llm
weight: 2
---

PASS only if the answer does both:

- says separate typed arrays (`Float32Array` or `Float64Array`) per field will usually make the
  loop faster;
- explains why: the values sit contiguously in memory as raw numbers (better cache use and no
  per-object pointer chasing or boxing, fewer garbage-collected objects), and it notes that the
  gain should be measured, for example with `performance.now()` in the browser.
