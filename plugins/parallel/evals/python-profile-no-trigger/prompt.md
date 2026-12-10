---
description: Negative trigger check. A Python cProfile question must be answered without loading the HPC skill.
tags: [ch03, negative-trigger, profiling]
max_turns: 4
allowed_tools: [Read, Glob, Grep, Skill]
---

I profiled my Python data-cleaning script with `python -m cProfile -s tottime clean.py`. The top
of the report is:

```text
   ncalls  tottime  percall  cumtime  percall filename:lineno(function)
  1200000    4.812    0.000    6.930    0.000 clean.py:41(normalize_row)
  1200000    1.544    0.000    1.544    0.000 {method 'split' of 'str' objects}
        1    0.902    0.902    9.871    9.871 clean.py:12(main)
   300000    0.611    0.000    0.611    0.000 {built-in method builtins.sorted}
```

Which function should I optimize first, and what is the difference between tottime and cumtime?
