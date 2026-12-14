---
description: Applies the latency plus size over bandwidth network model with correct units and rejects a rule of thumb that is off by a factor of 1000.
tags: [ch04, network, mpi, performance-model]
max_turns: 6
allowed_tools: [Read, Glob, Grep, Skill]
---

Our 2D MPI stencil code runs on 1024 ranks. Every time step, each rank exchanges one ghost row
of 2000 doubles with each of its 4 neighbours (4 messages sent per rank), and then all ranks
call `MPI_Allreduce` on one double to agree on the next time step. The compute part of a time
step takes 20 ms per rank.

The cluster network has 1.5 microseconds MPI latency and 25 GB/s bandwidth per link. A textbook
gives the rule of thumb "1 MB takes 1 s, 1 KB takes 1 ms" for network messages, so my colleague
estimates the four 16 KB ghost messages at 4 x 16 ms = 64 ms per step and wants to rewrite the
code to send fewer, larger messages.

Estimate the time of one ghost message, of the four ghost messages, and of the allreduce. Is the
colleague right?
