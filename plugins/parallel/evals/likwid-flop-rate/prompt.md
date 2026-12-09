---
description: Reads a likwid MEM_DP report correctly, without adding the AVX FLOP rate a second time.
tags: [ch03, likwid, roofline]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I profiled our solver with `likwid-perfctr -C 0-15 -g MEM_DP ./solver` on an Intel server. The
summary table shows (Sum column):

```text
| DP [MFLOP/s] STAT            |  48210.4 |
| AVX DP [MFLOP/s] STAT        |  39874.0 |
| Memory bandwidth [MBytes/s] STAT | 160700.0 |
```

Following a textbook, I computed the FLOP rate as DP + 4 x AVX DP = 48210.4 + 4 x 39874.0 =
207706 MFLOP/s, about 208 GFLOP/s, and the arithmetic intensity as 207706 / 160700 = 1.29
FLOP/byte. Is this right? Where does the solver sit on the roofline?
