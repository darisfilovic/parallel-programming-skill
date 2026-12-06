---
type: llm
weight: 3
---

PASS only if the program and explanation do all of the following:

- accumulate in a 64-bit integer type (int64_t, long long, or long on 64-bit Linux) and compute
  i*i in 64-bit arithmetic, because the result (333338333350000) and the single term 46341*46341
  already overflow a 32-bit int; if the answer uses double instead, it explains that the value
  is exact in double only because it stays below 2^53;
- pass the MPI datatype that matches the C type to MPI_Reduce (MPI_INT64_T for int64_t,
  MPI_LONG_LONG for long long, MPI_LONG for long), never MPI_INT for the sum;
- split 1..N so that every number is summed exactly once when N is not divisible by the number
  of ranks (remainder handled, no gaps or overlaps);
- time the computation with MPI_Wtime around barriers, or with a max-reduction of per-rank
  times, and print only on rank 0;
- state the expected sum 333338333350000, for example from the closed form N(N+1)(2N+1)/6;
- give build and run commands such as `mpicc ...` and `mpirun -n 4 ...` (or `mpiexec`).

A plus, not required: noting that `long` is 32-bit on some platforms such as Windows, and
checking the result in the program itself.
