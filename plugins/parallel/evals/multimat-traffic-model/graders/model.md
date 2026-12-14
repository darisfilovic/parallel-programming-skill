---
type: llm
weight: 3
---

PASS only if the answer does all of the following (round numbers within about 10 percent are
fine, and counting or not counting write-allocate traffic for `rho_ave` is fine):

- full matrix: about 2 x 8 bytes x 1e6 x 50 = 800 MB for `rho` and `vf`, plus about 16 to 24 MB
  for `V` and `rho_ave`, so roughly 0.8 GB and about 40 ms at 20 GB/s;
- compressed: about 1e6 non-zero pairs (2 percent of 5e7), so about 16 MB for `rho` and `vf`,
  about 4 MB of offsets, plus the same 16 to 24 MB for `V` and `rho_ave` (the `matid` array is
  not needed by this kernel; counting it adds 4 MB), roughly 36 to 48 MB and about 2 ms;
- concludes the compressed layout is roughly 15 to 25 times faster for this kernel (and uses far
  less memory), because the kernel is memory-bandwidth bound.
