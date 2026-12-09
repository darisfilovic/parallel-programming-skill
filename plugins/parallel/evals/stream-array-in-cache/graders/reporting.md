---
type: llm
weight: 2
---

PASS only if the answer does at least two of the following:

- says the rerun DRAM result should come out below the 96 GB/s theoretical value (typically a
  large fraction of it), and that this measured value is the bandwidth roof for DRAM;
- says the cache-resident numbers can still be kept, but only as a cache (L3) roof, labelled
  as such, not as memory bandwidth;
- recommends pinning the threads (for example `OMP_PROC_BIND` and `OMP_PLACES`) or running
  several times and taking the best rate;
- notes that STREAM reports decimal MB/s (10^6 bytes) and counts only the bytes the kernel
  names, so write-allocate traffic makes the real traffic higher than the reported rate;
- notes that results from a modified or non-conforming STREAM run must be labelled as such
  when published.
