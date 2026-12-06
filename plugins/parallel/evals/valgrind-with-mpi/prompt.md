---
description: Runs Valgrind on an MPI program correctly, one log per rank, and handles MPI library noise.
tags: [ch02, mpi, valgrind]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

My MPI program crashes now and then on 4 ranks with a segfault, never on 1 rank. I want to check
it with Valgrind. I tried `valgrind mpirun -n 4 ./solver` and the output is useless. What is the
right way to run it, and how do I read the result when four ranks write to the same terminal?
Open MPI prints hundreds of warnings from inside the library too. Are those my bugs?
