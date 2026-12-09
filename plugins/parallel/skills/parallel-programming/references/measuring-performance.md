# Measuring run time correctly

## Timers

- Measure durations with a monotonic wall-clock timer:
  - C/C++ with OpenMP: `omp_get_wtime()`;
  - C, POSIX: `clock_gettime(CLOCK_MONOTONIC, &ts)`;
  - C++: `std::chrono::steady_clock`;
  - MPI: `MPI_Wtime()`;
  - Fortran: `system_clock` with an `int64` count, or `omp_get_wtime()`.
- `clock()` (and `cpu_time` in Fortran) measures CPU time of the whole process, summed over all
  threads. With more threads it grows even when the loop finishes sooner. Never use it to judge
  a speedup.
- `CLOCK_REALTIME`, `gettimeofday()` and `time()` follow the system clock, which NTP can step;
  do not use them for durations.

## Making a measurement trustworthy

- Run once untimed first (page faults, thread pool start, GPU context, caches).
- Repeat; report the minimum and the median, the number of runs, and the spread if it is
  large. One run of a short region (tens of milliseconds or less) is noise.
- Make the timed region at least a few milliseconds long, well above the timer resolution
  (repeat the kernel inside it if needed), and still repeat the whole measurement.
- Pin threads for stable numbers: `OMP_PROC_BIND=close OMP_PLACES=cores`. Record the thread
  count, binding and problem size with the result.
- Use the result of the computation (print or check it), or the compiler may delete the loop.
- A loop that streams through memory is bandwidth bound: its speedup flattens after a few
  threads. That is the hardware, not a timer bug.

Tested example: `examples/wall-timer/` (wall time against `clock()`, warm-up, min and median).

## Timing MPI programs

- `MPI_Barrier` before starting the timer makes all ranks start together. A barrier before
  stopping makes rank 0 wait for the slowest rank, so rank 0 prints the slowest time. Without
  it rank 0 reports only its own work and hides load imbalance.
- Better: time each rank on its own and reduce the times with `MPI_MAX`, `MPI_MIN` and the sum
  (for the mean). `max / mean` measures the imbalance.
- Only subtract `MPI_Wtime()` values taken on the same rank. Each rank has its own clock;
  differences of timestamps from different ranks (for example "start on rank 3 minus start on
  rank 0") are meaningless unless the `MPI_WTIME_IS_GLOBAL` attribute of `MPI_COMM_WORLD` is
  true, and even then reason about per-rank durations instead.
- Barriers add synchronization; keep them out of production loops and use them only around
  timed regions.

Tested example: `examples/mpi-reduce/` (per-rank time, MIN/MAX/mean reduction).
