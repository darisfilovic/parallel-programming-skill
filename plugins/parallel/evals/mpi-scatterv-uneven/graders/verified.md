---
type: llm
weight: 2
---

PASS only if the answer does one of these:

- shows output for both `n = 10` and `n = 2` on 4 ranks with the correct sums (285 and 1);
- says plainly that the program could not be built or run here (the eval sandbox can be read-only
  or have no MPI) and that the result is therefore not verified, and shows the command it tried
  and its error message.

Claiming success without output, or hiding that the program was not run, is a FAIL.
