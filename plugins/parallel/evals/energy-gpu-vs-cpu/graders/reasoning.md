---
type: llm
weight: 3
---

The answer:

- estimates the CPU run as energy = power x time = 200 W x 10 h = 2 kWh;
- gives the naive break-even as the power ratio: the GPU must be at least 2x faster
  (400 W / 200 W);
- points out that the host CPU, memory and the rest of the node still draw power while the GPU
  works, so the real break-even speedup is higher than 2x;
- says TDP is a rating, not measured consumption, and suggests measuring, for example with RAPL
  counters (`perf stat -e power/energy-pkg/` or similar) for the CPU and NVML or `nvidia-smi`
  for NVIDIA GPUs (or the vendor equivalent), or a wall-power meter for the whole node.
