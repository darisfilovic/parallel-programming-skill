---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- says the claim is not a fair comparison of architectures, because the baseline uses one of 64
  cores, no vectorization and no compiler optimization;
- recommends building an optimized CPU baseline (at least `-O2` or `-O3`, vectorized, and
  parallel with OpenMP or MPI on all cores) and comparing the GPU against that whole node;
- distinguishes the two kinds of numbers: a serial-to-parallel speedup (relative to a serial
  baseline) and a comparison between architectures (optimized CPU node versus GPU), and says to
  report them separately;
- says the report should name the hardware (CPU and GPU), the compiler or its flags or
  optimization level, and how the time was measured or what it covers (for example the problem
  size, or whether data transfers to the GPU are included).

A plus, not required: release years or generations of the CPU and GPU, or comparing per watt or
per cost.
