---
description: Explains what the barriers around an MPI timed region do and how to time the slowest rank correctly.
tags: [ch02, mpi, timing]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

I time an MPI kernel like this. Each rank does a different amount of work.

```c
#include <mpi.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv) {
    int rank, nprocs;
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nprocs);

    MPI_Barrier(MPI_COMM_WORLD);          /* barrier A */
    double t0 = MPI_Wtime();

    for (int k = 0; k <= rank; k++)       /* stand-in for uneven work: */
        usleep(100000);                   /* 0.1 s per step, rank + 1 steps */

    MPI_Barrier(MPI_COMM_WORLD);          /* barrier B */
    double t1 = MPI_Wtime();

    if (rank == 0) printf("time: %.6f s on %d ranks\n", t1 - t0, nprocs);
    MPI_Finalize();
    return 0;
}
```

What exactly do barrier A and barrier B do here? What would rank 0 print if I removed barrier B,
and what if I removed barrier A instead? Is this the best way to time the kernel?
