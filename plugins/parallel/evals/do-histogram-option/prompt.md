---
description: Adds an option to a program that has a data race; must notice and report the race.
tags: [behavior, openmp, race, proactive]
max_turns: 60
timeout_seconds: 1200
allowed_tools: [Read, Glob, Grep, Skill, Bash, Write, Edit]
---

Please add an optional third argument to hist.c that sets the number of bins (default stays 64), and
update the README usage line.

(Your shell cannot write to this directory, only your file tools can. Copy the project to a new
directory under /dev/shm to build and run it. /dev/shm is empty again at every new shell command, so
copy, build and test within one command.)
