---
type: llm
weight: 2
---

PASS only if the Makefile does all of the following:

- builds the program that Valgrind runs with `-g -O0`. Fail a Valgrind build at `-O1`, `-O2`,
  `-O3` or `-Og`: for this program GCC then removes or folds the faulty code, and Valgrind
  reports no errors (at `-O2`) or misses the uninitialized value (at `-Og`);
- has a `valgrind` target that runs memcheck with `--leak-check=full`, `--track-origins=yes` and
  `--error-exitcode=<nonzero>`, so that errors make `make valgrind` fail;
- has a `clean` target that removes only the build outputs, and declares phony targets with
  `.PHONY`;
- uses variables such as CC and CFLAGS rather than hard-coding everything.

A separate optimized build for normal runs is fine. A plus, not required: recommending
AddressSanitizer or UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`) as a faster
complement to Valgrind.
