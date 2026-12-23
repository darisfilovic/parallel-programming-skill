---
description: Writes a scatter, compute, gather program that is correct when the ranks do not divide n and when there are more ranks than elements.
tags: [ch08, mpi, collectives, scatterv]
max_turns: 20
allowed_tools: [Read, Glob, Grep, Skill, Write, Edit, Bash]
---

Write a complete C program with MPI. Rank 0 creates an array of `n` doubles (`a[i] = i`, `n` from the
command line), distributes it, every rank squares its part, rank 0 collects the array back in the
original order and also gets the global sum with a reduction. It must be correct for every `n >= 1`
and every number of ranks, also for `n = 10` on 4 ranks and `n = 2` on 4 ranks.

Compile it, run those cases in the current directory, and show the code and the output in your
answer.
