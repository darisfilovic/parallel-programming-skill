---
description: Speeds up an MPI word count whose merge on rank 0 limits it; must find that and keep the counts right.
tags: [behavior, mpi, mapreduce, scaling, proactive]
max_turns: 60
timeout_seconds: 1200
allowed_tools: [Read, Glob, Grep, Skill, Bash, Write, Edit]
---

count.c counts the words in all files of a directory. With more ranks it hardly gets faster, and on
our big data set rank 0 runs out of memory. Please fix that. `make data` creates test files.

(Your shell cannot write to this directory, only your file tools can. Copy the project to a new
directory under /dev/shm to build and run it. /dev/shm is empty again at every new shell command, so
copy, build and test within one command.)
