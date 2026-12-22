---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- says the algorithm in the question is a correct Kahan summation;
- names the cause: `-Ofast` turns on `-ffast-math` (associative math), which lets the compiler
  treat `(t - s) - y` as zero, so the correction disappears and a plain sum is left;
- gives a working fix: build without `-Ofast`/`-ffast-math` (for example `-O3`), at least for
  the file or function with the summation.
