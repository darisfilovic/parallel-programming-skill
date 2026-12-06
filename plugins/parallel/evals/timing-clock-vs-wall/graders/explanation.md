---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- explains that `clock()` returns processor (CPU) time summed over all threads of the process,
  not elapsed wall-clock time, so more threads make it grow even when the loop finishes sooner;
- replaces it with a wall-clock timer that cannot jump backwards, such as `omp_get_wtime()` or
  `clock_gettime(CLOCK_MONOTONIC, ...)`, and does not recommend `CLOCK_REALTIME` or
  `gettimeofday` for measuring durations;
- says the timed region is very short (tens of milliseconds), so a single measurement is noisy,
  and suggests repeating it and reporting the minimum or median, after a warm-up run.

A plus, not required: noting that this loop is limited by memory bandwidth, so the speedup
flattens out after a few threads; noting that thread start-up is included in the first timed
parallel region.
