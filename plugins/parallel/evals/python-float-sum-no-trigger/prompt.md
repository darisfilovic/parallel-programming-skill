---
description: Negative trigger check. A Python float summation question must be answered without loading the HPC skill.
tags: [ch05, negative-trigger, floating-point]
max_turns: 4
allowed_tools: [Read, Glob, Grep, Skill]
---

In Python, `sum([0.1] * 10) == 1.0` was False on my old laptop, but `math.fsum([0.1] * 10) == 1.0`
is True. Why is that, and which one should I use to add up invoice amounts?
