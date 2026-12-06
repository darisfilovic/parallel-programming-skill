---
description: Applies Amdahl's and Gustafson-Barsis's laws and explains strong versus weak scaling.
tags: [ch01, performance-model]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I profiled our solver: 90% of the run time is in loops that parallelize perfectly, and the other
10% is serial setup and I/O.

1. What speedup can I expect on 16 and on 64 cores for the same input, and what is the upper
   limit?
2. My advisor says that on 64 cores we should run a 64 times larger mesh instead. What speedup
   does that give, and why is it so different?
3. Which of the two numbers should I put in a paper, and how do I label them?

Show the formulas and the numbers.
