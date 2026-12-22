---
description: Negative trigger check. Vectorizing a NumPy loop must be answered without loading the HPC skill.
tags: [ch06, negative-trigger, python]
max_turns: 4
allowed_tools: [Read, Glob, Grep, Skill]
---

My Python code is slow. How do I vectorize this loop with NumPy?

```python
out = []
for a, b in zip(xs, ys):
    if b > 0:
        out.append(a / b)
    else:
        out.append(0.0)
```

`xs` and `ys` are lists with about a million floats each.
