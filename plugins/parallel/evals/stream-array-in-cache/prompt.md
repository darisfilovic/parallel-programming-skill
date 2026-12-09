---
description: Spots a STREAM result above the theoretical DRAM bandwidth, explains that the arrays fit in cache and applies the array-size rule.
tags: [ch03, stream, bandwidth]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I want the memory bandwidth of my desktop for a roofline plot. It has a 16-core CPU with 128 MB
of L3 cache in total and two channels of DDR5-6000. I built STREAM 5.10 with
`gcc -O3 -march=native -fopenmp -DSTREAM_ARRAY_SIZE=2000000` so that it finishes quickly, and ran
it with 16 threads. It reports:

```text
Function    Best Rate MB/s
Copy:           385112.4
Scale:          371950.8
Add:            402337.1
Triad:          398420.6
```

So my memory bandwidth is about 400 GB/s? Which number should I put in the roofline?
