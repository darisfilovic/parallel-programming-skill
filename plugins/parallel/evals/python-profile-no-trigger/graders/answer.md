---
type: llm
weight: 2
---

PASS only if the answer does both:

- names `normalize_row` as the first target (largest tottime, and most of the total run time
  through its cumtime);
- explains that tottime is time spent in the function itself, excluding the functions it
  calls, and cumtime includes the time of the functions it calls.
