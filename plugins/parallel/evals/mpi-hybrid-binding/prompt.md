---
description: Finds the thread level errors in a hybrid MPI and OpenMP program and the binding that puts all threads of a rank on one core.
tags: [ch08, mpi, openmp, hybrid, affinity]
max_turns: 10
allowed_tools: [Read, Glob, Grep, Skill]
---

We added OpenMP to our MPI code. On a node with two 16-core sockets, 4 ranks with 8 threads each run
almost 8 times slower than 32 pure MPI ranks. Sometimes the run also crashes inside the MPI library.

```c
int provided;
MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
if (provided != MPI_THREAD_FUNNELED) { MPI_Finalize(); exit(0); }
...
#pragma omp parallel for
for (int k = 0; k < nneighbors; k++)
    MPI_Sendrecv(sbuf[k], cnt[k], MPI_DOUBLE, nbr[k], 0,
                 rbuf[k], cnt[k], MPI_DOUBLE, nbr[k], 0, comm, MPI_STATUS_IGNORE);
```

The job script (Open MPI 5):

```sh
export OMP_NUM_THREADS=8
export OMP_CPU_BIND=true
mpirun -n 4 --bind-to core ./app
```

What is wrong in the code and in the job script? Give corrected versions of both.
