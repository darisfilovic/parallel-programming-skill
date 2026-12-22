---
type: llm
weight: 4
---

PASS only if the answer does both:

- gives code that lets clang vectorize the square root and divisions without any flag that assumes
  there are no NaNs. Any of these is fine: a SIMD loop that stores the `dt` values of a block (or
  one minimum per lane) in a small array, with the final minimum taken in a separate loop; vector
  intrinsics or vector types; an integer minimum on the bit patterns if NaN values are replaced or
  excluded first. Only rewriting the `if` as a ternary or `fmin` inside the same floating-point
  reduction is a FAIL;
- lists the flags for both compilers, with at least `-fno-math-errno` for both and
  `-fno-trapping-math` for gcc (when intrinsics are used, flags are not needed), and without
  `-ffinite-math-only`, `-fno-honor-nans` or `-ffast-math`.
