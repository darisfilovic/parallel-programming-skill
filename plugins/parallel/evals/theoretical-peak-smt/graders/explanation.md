---
type: llm
weight: 2
---

PASS only if the answer does all of the following:

- computes the peak as cores x clock x double lanes per vector (4 for 256-bit) x FMA units (2) x
  2 flops per FMA = 8 x 4.0 x 4 x 2 x 2 = 512 GFLOP/s;
- states that SMT threads share the same vector and FMA units, so SMT does not raise the peak
  FLOP rate, and that the colleague's "128-way" figure is wrong for this purpose (it multiplies
  by SMT threads, and 8 lanes is the single-precision width, not double);
- estimates that a single-threaded scalar loop reaches only a small fraction of peak: one core is
  1/8 and scalar code uses 1 of 4 lanes, so at most 1/32 (about 3%) with both FMA units busy,
  and about 1-2% or less for a typical loop without FMA (any figure from about 0.8% to 3% with
  sound reasoning is fine).

A plus, not required: noting that real loops are often limited by memory bandwidth rather than
by peak FLOPs.
