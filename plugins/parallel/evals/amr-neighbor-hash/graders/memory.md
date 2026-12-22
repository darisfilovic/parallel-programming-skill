---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- computes the finest grid as 1024 x 2^8 = 262,144 cells per side, about 6.9e10 buckets
  (2^36), about 275 GB (256 GiB) of 4-byte ints;
- says `imax * jmax` overflows 32-bit `int`;
- recommends a compact hash (hash table with collision handling, sized to a small multiple of
  the 20 million cells, storing the key and the cell), or an equivalent sparse structure such as
  one hash per level or a sorted Morton/Z-order key list, together with writing only one or a
  few entries per cell instead of filling every covered bucket.
