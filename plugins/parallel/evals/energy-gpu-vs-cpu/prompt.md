---
description: Estimates the energy break-even speedup for a GPU port and says how to measure energy instead of guessing.
tags: [ch01, performance-model, energy]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our simulation runs on one 32-core server CPU rated at 200 W TDP and takes 10 hours per run. We
could port it to a GPU rated at 400 W. How much faster does the GPU version have to be before it
actually saves energy? How much energy does one CPU run use, and how would I measure the real
numbers instead of estimating?
