---
description: Plans the parallelization of a legacy serial code with preparation, profiling, incremental changes and tests.
tags: [ch02, workflow]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I wrote a serial 2D shallow-water simulation in C during my PhD. It has no tests, the only copy
lives in a folder on my laptop, and it builds only with the compiler I happened to use. Now three
other developers will join me to turn it into a parallel tool that other researchers can use on
clusters. Runs take about 20 hours and users want larger meshes than fit in one node's memory.

Give me a concrete plan for the first months. What do we do before writing any parallel code, and
how do we work once parallelization starts?
