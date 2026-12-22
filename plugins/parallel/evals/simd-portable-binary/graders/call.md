---
type: llm
weight: 3
---

PASS only if the answer does both:

- says the call to `flux` in another file blocks vectorization, because the compiler cannot see
  or inline its body;
- gives a working fix: move the body into a header as `static inline` (or an always-inline
  function) so that it is compiled inside each clone, or provide vector versions with
  `#pragma omp declare simd` on the declaration and the definition, or link-time optimization
  that inlines it into the clones.
