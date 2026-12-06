---
description: Reports a GPU speedup fairly, separating serial-to-parallel speedup from a comparison between architectures.
tags: [ch01, performance-model, reporting]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

We ported our particle code to a GPU. It runs 40 times faster than our original version, which
is single-threaded C compiled with `-O0`, on a dual-socket server with 2 x 32 cores. I want to
write "40x speedup from the GPU" in the abstract of our paper. Is that a fair claim? If not, what
should we measure and how should we state it?
