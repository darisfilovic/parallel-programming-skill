---
description: Explains lazy allocation and the platform-dependent units of ru_maxrss, and names reliable peak-memory measurements.
tags: [ch03, memory, profiling]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

For our memory-per-rank estimate I added this to the end of our C program:

```c
struct rusage ru;
getrusage(RUSAGE_SELF, &ru);
printf("peak memory: %ld\n", ru.ru_maxrss);
```

The program does `malloc` of a 16 GiB array at start-up and fills it during the run. On a
Mac it prints `17179869184`, on my colleague's Linux box `16777216`, so he says my version
uses 1024 times more memory. And while it runs, `top` shows only a few hundred MB at first, then
it grows slowly. What is going on, and how do we measure peak memory properly?
