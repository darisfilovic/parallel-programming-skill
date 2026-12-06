---
type: llm
weight: 2
---

The answer:

- uses Amdahl's law for the fixed-size case, S(N) = 1 / (s + p/N), giving about 6.4 on 16 cores,
  about 8.8 on 64 cores, and a limit of 10 (1/s) however many cores are added;
- uses Gustafson-Barsis's law for the scaled case, S(N) = N - s(N - 1), giving 57.7 on 64 cores;
- names the fixed-size case strong scaling and the growing-problem case weak scaling;
- says both are ideal upper bounds (they ignore communication, load imbalance and memory
  bandwidth), so measured numbers will be lower;
- recommends reporting them as separate, clearly labeled results (strong versus weak scaling,
  with the baseline and the hardware stated), not as one "speedup".
