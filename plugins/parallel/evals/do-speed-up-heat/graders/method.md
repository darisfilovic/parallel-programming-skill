---
type: llm
weight: 3
---

Judge the final report to the user. PASS if it does all of the following:

- gives a measured run time of the original program and of the new one, for a stated problem size;
- says that the results were compared with those of the original program, and how they agree;
- shows how much comes from the serial changes together and how much from threads, for example with
  a time for one thread and for several. The serial changes need not be timed one by one.

FAIL if any speedup is claimed without the times behind it.
