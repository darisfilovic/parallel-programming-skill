---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- finds the out-of-bounds write and read: both loops use `i <= 10` on a 10-element array;
- finds that `ipos` is used uninitialized when it is copied into the array, and that `ival` is
  uninitialized when the program is not given exactly one argument;
- finds the memory leak (`iarray` is never freed) and the unchecked `malloc` result;
- explains that, in a build with `-O0 -g`, Valgrind reports "Conditional jump or move depends on
  uninitialised value(s)" at the comparison in the second loop, where the value first decides a
  branch, not at the line that copied it, and that `--track-origins=yes` traces the value back
  to where it was created (the stack allocation in `main`);
- gives a fixed program that initializes the values, stays in bounds, checks `malloc`, frees the
  memory, and produces some observable result.

A plus, not required: explaining that the clean `-O2` run proves nothing, because the optimizer
may delete code whose results are never used; suggesting `strtol` with error checking instead of
`atoi`; mentioning clang's `-Wuninitialized` or GCC's `-fanalyzer`.
