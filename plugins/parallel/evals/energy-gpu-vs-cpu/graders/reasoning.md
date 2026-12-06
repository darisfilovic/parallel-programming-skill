---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- estimates the CPU run as energy = power x time = 200 W x 10 h = 2 kWh;
- includes the 60 W the node draws during the GPU run, so the break-even speedup is
  (400 + 60) / 200 = 2.3x, not the naive 2x from the power ratio alone;
- says a TDP is a rating, not measured consumption, and suggests measuring instead, for example
  RAPL energy counters (`perf stat -e power/energy-pkg/` or similar) for the CPU, NVML or
  `nvidia-smi` for NVIDIA GPUs (or the vendor equivalent), or a wall-power meter for the node.
