---
description: Explains run-to-run differences in parallel floating-point results and sets up tolerance-based MPI tests with modern CMake and CTest.
tags: [ch02, testing, cmake, mpi]
max_turns: 8
allowed_tools: [Read, Glob, Grep, Skill]
---

Our MPI code prints the total mass at the end of a run. On 1 rank it prints `293548.218`, on 4
ranks `293548.384`. Our test compares the output text exactly, so it fails on 4 ranks.

Is this a bug? Then give me a CMakeLists.txt for the C program `wave.c` that builds it with MPI
and registers CTest tests that run it on 1 and 4 ranks and compare the output to a stored
reference file with a numerical tolerance. Our build machines have CMake 3.28 to 4.x.
