---
description: Plans hot-spot profiling for a long multithreaded run where Callgrind is too slow, choosing a reduced input or a sampling profiler.
tags: [ch03, profiling, callgrind]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our C++ simulation runs about 6 hours on 32 OpenMP threads, built with `-O3`. I want a call graph
with the hot spots before we start parallelizing the rest. I ran
`valgrind --tool=callgrind ./sim input.cfg` and after an hour it had barely started, so I gave up.
How should I profile this?
