---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- computes the theoretical DRAM bandwidth as 6000 MT/s x 8 bytes x 2 channels = 96 GB/s (about
  89 GiB/s) and says that a measured 400 GB/s is impossible from DRAM;
- explains that the three arrays (2,000,000 doubles = 16 MB each, 48 MB in total) fit in the
  128 MB L3 cache, so the run measured cache bandwidth, not memory bandwidth;
- applies the STREAM sizing rule: each array must be at least about four times the total
  last-level cache used, so here at least about 64 million doubles per array (4 x 128 MB / 8
  bytes; any value from about 60 to 70 million, or a larger value justified by the rule, is
  fine), and says to rebuild and rerun with that size.
