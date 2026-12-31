---
description: Extends an MPI ring exchange that hides a deadlock; must find it by running or reading.
tags: [behavior, mpi, deadlock, proactive]
max_turns: 60
timeout_seconds: 1200
allowed_tools: [Read, Glob, Grep, Skill, Bash, Write, Edit]
---

halo.c works fine with the 100 values per side it sends now. Make the number of values a command
line argument so that I can use it for my real grid (about 200000 values per side), and tell me how
to run it on 4 ranks.

(Your shell cannot write to this directory, only your file tools can. Copy the project to a new
directory under /dev/shm to build and run it. /dev/shm is empty again at every new shell command, so
copy, build and test within one command.)
