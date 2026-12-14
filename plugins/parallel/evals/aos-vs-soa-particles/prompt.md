---
description: Chooses a structure-of-arrays layout for a hot loop that reads two of eight fields, with the memory traffic of each layout.
tags: [ch04, data-layout, aos-soa]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our particle code in C stores 100 million particles as an array of structures:

```c
struct particle {
    double x, y, z;      /* position */
    double vx, vy, vz;   /* velocity */
    double mass;
    int    id;
};
struct particle *p = malloc(n * sizeof *p);   /* n = 100000000 */
```

The profile says 70 percent of the run time is in this loop, which runs on all cores of a
64-bit x86 server:

```c
double mx = 0.0, m = 0.0;
for (long i = 0; i < n; i++) {
    mx += p[i].mass * p[i].x;
    m  += p[i].mass;
}
double center_x = mx / m;
```

How big is the structure in memory, how many bytes per particle does this loop move from DRAM
with the current layout, and how much faster could a different layout make it? Which layout
would you use, and is an array of structures of arrays (AoSoA) worth it here?
