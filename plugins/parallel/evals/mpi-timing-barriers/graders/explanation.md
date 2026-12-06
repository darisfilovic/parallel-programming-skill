---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- explains that barrier A makes all ranks start the timer together, and barrier B makes rank 0
  stop its timer only after the slowest rank has finished, so rank 0 prints the time of the
  slowest rank (about 0.1 s times the number of ranks here);
- says that without barrier B rank 0 measures only its own work (about 0.1 s), hiding the load
  imbalance;
- says that without barrier A the ranks start timing at different moments, so rank 0's number
  also includes, or misses, the time other ranks spent arriving;
- recommends a better pattern: each rank measures its own elapsed time and the program reduces
  the times with MPI_MAX (MIN and average as well, to show the imbalance);
- does not compare raw MPI_Wtime timestamps between ranks as if the clocks were synchronized.

A plus, not required: noting that a barrier does not release all ranks at the same instant and
has its own cost; repeating the measurement after a warm-up; mentioning MPI_WTIME_IS_GLOBAL.
