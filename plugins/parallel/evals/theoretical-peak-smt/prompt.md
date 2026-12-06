---
description: Computes a CPU's theoretical double-precision peak without counting SMT as extra FP throughput.
tags: [ch01, performance-model]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

A workstation has 8 cores with 2-way SMT (16 hardware threads), runs at 4.0 GHz all-core, and
each core has two 256-bit FMA units.

What is its theoretical double-precision peak in GFLOP/s? Roughly what fraction of that peak can
a single-threaded, non-vectorized double-precision loop reach? A colleague says the machine has
"128-way parallelism" because 16 threads times 8 lanes. Is that right?
