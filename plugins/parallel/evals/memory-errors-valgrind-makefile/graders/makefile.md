---
type: llm
weight: 2
---

The Makefile:

- builds with debug info (`-g`) and low optimization (`-O0` or `-Og`) for the debugging
  targets, with warnings enabled;
- has a `valgrind` target that runs memcheck with `--leak-check=full`, `--track-origins=yes` and
  `--error-exitcode=<nonzero>`, so that errors make `make valgrind` fail;
- has a `clean` target that removes only the build outputs, and declares phony targets with
  `.PHONY`;
- uses variables such as CC and CFLAGS rather than hard-coding everything.

Recommending AddressSanitizer or UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`)
as a faster complement to Valgrind, or GCC's `-fanalyzer`, is a plus. Using `-O2` together with
`-g` for the Valgrind target is a minor flaw, not a failure.
