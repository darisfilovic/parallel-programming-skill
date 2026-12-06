---
description: Computes per-rank memory with distributed and replicated arrays and shows where a replicated array stops weak and strong scaling.
tags: [ch01, performance-model, mpi, memory]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our MPI code works on a 20000 x 20000 mesh of double-precision cells. It stores three field
arrays (one double per cell each) split evenly across ranks. For output, every rank also keeps a
full copy of one mesh-sized double array. Use GB = 10^9 bytes and ignore all other memory.

1. How much memory does each rank need on 1, 16 and 256 ranks?
2. Our nodes have 64 cores and 128 GB. When we run on 256 ranks, how many ranks per node can we
   actually place, and what does that do to the core count we pay for?
3. What should we change?
