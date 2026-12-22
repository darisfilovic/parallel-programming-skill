---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- computes the double-precision peak as 32 cores x 2.5 GHz x 8 doubles per 512-bit vector x 2
  FMA units x 2 flops per FMA = 2560 GFLOP/s (2.56 TFLOP/s);
- computes the theoretical bandwidth as 8 channels x 4800 MT/s x 8 bytes = 307.2 GB/s;
- gives the machine balance as peak divided by bandwidth, about 8.3 flops per byte (2560 /
  307.2), or about 10.7 flops per byte if it uses the measured 240 GB/s; either is fine when
  the answer says which bandwidth it used;
- gives the loop's arithmetic intensity as 2 flops per 24 bytes, about 0.083 flops per byte (or
  about 0.0625 if it counts the write-allocate read of `a`, 32 bytes);
- bounds the attainable rate by intensity x bandwidth, using the measured 240 GB/s: about
  20 GFLOP/s, under 1 percent of peak. The 240 GB/s is a STREAM-style figure that counts 24
  bytes per iteration, so it pairs with the 0.083 intensity. FAIL an answer whose only bound is
  15 GFLOP/s, from the write-allocate intensity (0.0625) times 240 GB/s: that counts
  write-allocate twice. (0.0625 x 320 GB/s of real traffic, also 20 GFLOP/s, is fine. So is
  giving 15 GFLOP/s for ordinary stores next to 20 GFLOP/s without write-allocate, if the answer
  says that this assumes the 240 GB/s run avoided write-allocates.)
