---
description: Negative trigger check. A PyTorch out-of-memory question must be answered without loading the HPC skill.
tags: [ch09, negative-trigger, python, gpu]
max_turns: 4
allowed_tools: [Read, Glob, Grep, Skill]
---

I train a small image classifier in PyTorch on one GPU and get `CUDA out of memory` with batch size
128. It works with 32. How can I keep an effective batch size of 128?
