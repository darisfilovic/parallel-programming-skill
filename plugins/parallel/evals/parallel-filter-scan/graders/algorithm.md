---
type: llm
weight: 3
---

PASS only if the answer gives OpenMP code that does all of the following:

- counts the survivors per thread or per block in a first parallel pass;
- turns the counts into starting offsets with an exclusive prefix sum (scan);
- writes in a second parallel pass, each thread or block from its own offset;
- uses the same split of the iterations in both passes (explicit bounds, fixed blocks, or
  `schedule(static)` loops with the same bounds and team), so the order is preserved and there
  is no data race.

An answer that uses the OpenMP `scan` directive with `reduction(inscan, +: ...)` correctly is
also a PASS.
