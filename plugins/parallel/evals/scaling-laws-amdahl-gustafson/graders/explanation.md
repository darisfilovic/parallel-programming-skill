---
type: llm
weight: 2
---

PASS only if the answer does all of the following:

- uses Amdahl's law for the fixed-size case, S(N) = 1 / (s + p/N), giving about 6.4 on 16 cores,
  about 8.8 on 64 cores, and a limit of 10 (1/s) however many cores are added;
- uses Gustafson-Barsis's law for the scaled case, S(N) = N - s(N - 1), giving 57.7 on 64 cores;
- says the fixed-size case is strong scaling and the growing-problem case is weak scaling;
- says both numbers are ideal upper bounds or model predictions, not measurements, and that they
  assume no parallel overhead or name at least one real overhead that lowers them (for example
  communication, load imbalance, synchronization or memory bandwidth);
- recommends reporting the two as separate, labeled results (strong versus weak scaling, with
  the baseline and the hardware stated), not as one "speedup".

Small rounding differences (8.77 or 8.8) are fine.
