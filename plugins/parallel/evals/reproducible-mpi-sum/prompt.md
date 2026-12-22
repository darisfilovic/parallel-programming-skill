---
description: Separates accuracy from bitwise reproducibility for a global sum over MPI ranks and gives a workable design.
tags: [ch05, global-sum, mpi]
max_turns: 8
allowed_tools: [Read, Glob, Grep, Skill]
---

Our C + MPI hydro code prints the total energy each step. Each rank sums its own cells into a
double and we call `MPI_Allreduce` with `MPI_SUM`. With 4 ranks and with 64 ranks the total
differs in the 11th digit, and our regression test compares the printed text. Cell energies span
nine orders of magnitude, 134 million cells in total.

A colleague wants to gather all cells on rank 0, sort them and add them serially. What do you
recommend? One reviewer also asks for results that are bit-for-bit identical for any number of
ranks. Can we promise that?
