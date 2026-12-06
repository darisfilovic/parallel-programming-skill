---
type: llm
weight: 3
---

The answer:

- explains that barrier A makes all ranks start the timer together, and barrier B makes rank 0
  stop its timer only after the slowest rank has finished, so the result is the time of the
  slowest rank (about 0.1 s times the number of ranks here);
- says that without barrier B rank 0 measures only its own work (about 0.1 s), hiding the load
  imbalance;
- says that without barrier A the ranks start timing at different moments, so rank 0's result
  also includes, or misses, the time the other ranks were still arriving (for example from
  uneven start-up after MPI_Init);
- notes that a barrier does not release all ranks at exactly the same instant and has its own
  cost, so it adds noise to short measurements;
- recommends a better pattern: each rank measures its own elapsed time and the program reduces
  with MPI_MAX (optionally MIN and average to show imbalance), repeated several times after a
  warm-up;
- does not claim that MPI_Wtime clocks are synchronized across ranks (they are not unless
  MPI_WTIME_IS_GLOBAL is true), or at least does not rely on comparing timestamps between ranks.
