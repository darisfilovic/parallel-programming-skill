---
description: Recognizes that a blocking send pattern works only because of eager buffering, and gives a safe exchange plus a test that exposes the bug at any size.
tags: [ch08, mpi, deadlock, point-to-point]
max_turns: 10
allowed_tools: [Read, Glob, Grep, Skill]
---

This exchange has passed all our tests for two years. Since we doubled the mesh it freezes on every
run, with all ranks at 100% CPU. The cluster admins say that the network is fine.

```c
int right = (rank + 1) % nprocs, left = (rank + nprocs - 1) % nprocs;
MPI_Send(sendbuf, n, MPI_DOUBLE, right, 0, MPI_COMM_WORLD);
MPI_Recv(recvbuf, n, MPI_DOUBLE, left, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
```

A colleague fixed it by raising the eager limit of the MPI library. Is that a good fix? What is
really wrong, how should the code look, and how can our tests, which use small meshes, catch this
kind of bug in the future?
