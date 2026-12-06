---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- explains that `valgrind mpirun ...` checks the launcher, not the ranks, and that Valgrind goes
  after the launcher and its options: `mpirun -n 4 valgrind [options] ./solver`;
- separates the output per rank, for example with `--log-file=vg.%p.log` (one file per process
  ID) or `--log-file=vg.%q{OMPI_COMM_WORLD_RANK}.log`;
- says many reports from inside the MPI library are false positives or library internals, and
  suggests a suppression file (Open MPI ships `openmpi-valgrind.supp`) or focusing on the
  reports whose stack traces reach the user's own source files;
- recommends building with `-g` and low optimization (`-O0`) for the Valgrind run.

A plus, not required: suggesting AddressSanitizer with `mpicc -fsanitize=address -g` as a faster
alternative, and running a small problem size because Valgrind slows the program a lot.
