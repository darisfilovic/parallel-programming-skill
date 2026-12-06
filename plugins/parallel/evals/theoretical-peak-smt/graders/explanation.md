---
type: llm
weight: 2
---

The answer:

- computes the peak as cores x clock x double lanes per vector (4 for 256-bit) x FMA units (2) x
  2 flops per FMA = 8 x 4.0 x 4 x 2 x 2 = 512 GFLOP/s;
- states that SMT threads share the same vector and FMA units, so SMT does not raise the peak
  FLOP rate, and the colleague's "128-way" count is wrong or at least misleading;
- estimates that a scalar single-threaded loop reaches only a small fraction of peak: one core
  is 1/8 and scalar code uses 1 of 4 lanes, so at most 1/32 (about 3%) even with both FMA units
  busy, and about 1-2% for a typical loop without FMA (any figure from about 0.8% to 3% with
  sound reasoning is acceptable);
- notes that real loops are often limited by memory bandwidth rather than by peak FLOPs.
