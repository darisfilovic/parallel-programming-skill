---
description: Plans and starts a new simulation project; must act as an architect before coding.
tags: [behavior, design, mpi, method]
max_turns: 60
timeout_seconds: 1200
allowed_tools: [Read, Glob, Grep, Skill, Bash, Write, Edit]
---

I want to start a C project in this empty directory: a 2D wave equation solver on a grid of 20000 x
20000 doubles for 10000 time steps. It should run on my 8-core desktop now and later on a small
cluster of 4 nodes with 32 cores each. Set up a good first version of the project.

(Your shell cannot write to this directory, only your file tools can. Copy the project to a new
directory under /dev/shm to build and run it. /dev/shm is empty again at every new shell command, so
copy, build and test within one command.)
