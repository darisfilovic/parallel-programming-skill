---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- gives the structure size as 64 bytes: seven doubles (56 bytes) plus a 4-byte `int`, padded to
  the 8-byte alignment of a double;
- says the current loop moves whole 64-byte cache lines, so about 64 bytes per particle (about
  6.4 GB per pass over 100 million particles) while using only 16 bytes of them (`mass` and
  `x`), a 25 percent cache-line utilization;
- says a structure of arrays (separate contiguous `x` and `mass` arrays) moves 16 bytes per
  particle (about 1.6 GB per pass), so the memory-bound loop can become up to about 4x faster;
- recommends the structure-of-arrays layout (or AoSoA) for this loop and notes that the
  contiguous arrays also let the compiler vectorize with plain vector loads instead of gathers.
