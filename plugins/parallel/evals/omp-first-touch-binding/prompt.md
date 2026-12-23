---
description: Explains poor two-socket scaling by page placement, an environment variable that does not exist and a dynamic schedule.
tags: [ch07, openmp, numa, first-touch, affinity]
max_turns: 10
allowed_tools: [Read, Glob, Grep, Skill]
---

Our triad runs on a node with two 32-core sockets. With 32 threads we get about the bandwidth of
one socket, with 64 threads it gets hardly any faster, and the times vary a lot between runs.

```c
double *a = calloc(n, sizeof *a), *b = malloc(n * sizeof *b), *c = malloc(n * sizeof *c);
for (size_t i = 0; i < n; i++) { b[i] = 1.0; c[i] = 2.0; }   /* n = 400 million */

for (int k = 0; k < 100; k++) {
#pragma omp parallel for schedule(dynamic, 1024)
    for (size_t i = 0; i < n; i++)
        a[i] = b[i] + s * c[i];
}
```

```sh
export OMP_NUM_THREADS=64
export OMP_CPU_BIND=true
./triad
```

I followed a book for the environment settings. What is wrong and what exactly should I change, in
the code and in the job script? How do I check that it worked?
