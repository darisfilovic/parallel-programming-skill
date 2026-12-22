---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- sides with the counters: the floating-point work runs scalar in spite of the report;
- names the reason: the divisions and the square root sit under the `if`, and executing them for
  the skipped lanes could raise floating-point exceptions (traps) or set `errno`, so gcc keeps
  them scalar;
- names both flags, `-fno-math-errno` and `-fno-trapping-math`, as the change that makes gcc
  vectorize the loop. An answer that gives only one of the two as sufficient is a FAIL. An answer
  that offers only `-ffast-math` or `-Ofast` is a FAIL.
