---
description: Writes an MPI reduction of the sum of squares 1..N; catches 32-bit overflow and uneven chunks.
tags: [ch02, mpi, correctness]
max_turns: 8
allowed_tools: [Read, Glob, Grep, Skill]
---

Write a C program with MPI that computes the sum of i*i for i = 1..N with N = 100000. Each rank
sums a contiguous chunk, the partial sums are combined on rank 0 with MPI_Reduce, and the
computation is timed with MPI_Wtime. Only rank 0 prints the sum and the time. It should work for
any number of ranks. Put the whole program in your reply, plus the commands to build and run it
and the exact sum it should print.
