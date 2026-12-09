# Performance models: scaling laws, peak, memory, energy

Use these before writing parallel code, to decide whether a port is worth it, and after
measuring, to judge whether a result is plausible. Always show the formula and the numbers.

## Scaling laws

Let `s` be the serial fraction of the run time, `p = 1 - s` the parallel fraction, `N` the
number of processors.

- **Amdahl (fixed problem size, strong scaling):** `S(N) = 1 / (s + p/N)`. The limit for
  `N -> infinity` is `1/s`. Example: `s = 0.1` gives 6.4 on 16 cores, 8.8 on 64, never above 10.
- **Gustafson-Barsis (problem grows with N, weak scaling):** `S(N) = N - s(N - 1)`, where `s` is
  the serial fraction measured on the parallel run. Example: `s = 0.1`, `N = 64` gives 57.7.
- Strong scaling: same total problem, more processors; ideal time drops as `1/N`.
  Weak scaling: same problem per processor; ideal time stays constant.
- Both laws are upper bounds. They ignore communication, load imbalance, memory bandwidth and
  synchronization, so measured speedups are lower. Say so whenever you quote them.
- Report strong and weak scaling as separate, labeled results, each with its baseline, the
  hardware and the problem sizes. Never merge them into one "speedup".

## Theoretical peak FLOP rate

`peak = cores x clock x vector lanes x FMA units per core x 2` (an FMA counts as 2 flops).

- Lanes: 256-bit vectors hold 4 doubles or 8 floats; 512-bit hold 8 doubles.
- Use the all-core sustained clock under vector load, not the single-core turbo.
- **SMT (hyperthreads) does not add FP throughput:** sibling threads share the same vector and
  FMA units. Count physical cores. SMT can help latency-bound code, not peak.
- A single-threaded scalar loop on an 8-core AVX2 machine reaches at most 1/8 x 1/4 = 1/32 of
  peak with both FMA units busy, typically 1 to 2 percent. That gap is the case for threads
  plus vectorization.
- Get core counts, cache sizes and NUMA layout from `lscpu` and `lstopo` (hwloc), not from
  marketing pages.
- Peak alone rarely limits real loops; compare it with memory bandwidth on a roofline
  (`references/performance-limits.md`).

## Memory per rank and replicated data

- Distributed arrays shrink as `total / ranks`; replicated arrays (a full copy on every rank)
  do not. Per rank: `distributed / ranks + replicated`.
- Replication caps strong scaling (memory per rank stops falling) and weak scaling (total
  memory grows with the rank count). It also limits ranks per node:
  `floor(node memory / per-rank memory)`, leaving cores idle.
- Remove replication: write output with parallel I/O (MPI-IO, parallel HDF5, ADIOS2), gather
  in chunks, or let only a few ranks own global data.
- Use decimal GB (`10^9`) or GiB (`2^30`) consistently and say which.

## Energy

- Energy = power x time. A TDP is a thermal rating, not a measurement.
- Break-even speedup for a port: `(P_new + P_rest_of_node) / P_old`. Leaving out the idle
  host power under-states the speedup needed.
- Measure instead of estimating:
  - CPU package energy via RAPL: `perf stat -e power/energy-pkg/ ./app` (needs permission
    to read the counters; check `perf list | grep energy`);
  - NVIDIA GPUs via NVML: `nvidia-smi --query-gpu=power.draw --format=csv -lms 100`, or
    `nvidia-smi -q -d POWER`; AMD GPUs via the `amd-smi` tool (untested here: no AMD GPU);
  - the whole node with a wall-power meter or the BMC (`ipmitool dcmi power reading`).

## Fair speedup claims

- A speedup against a serial, unoptimized (`-O0`), single-core baseline says nothing about the
  GPU or the architecture. Build the best CPU baseline first: `-O2`/`-O3`, vectorized, parallel
  on all cores (OpenMP or MPI).
- Report two kinds of numbers separately:
  - parallel speedup: the parallel code against its own serial version;
  - architecture comparison: optimized CPU node against GPU node, same problem.
- State CPU and GPU models with their generation or release year (so readers can see whether
  the two are of the same era), compilers and flags, problem size, number of runs,
  and what the timer covers (with or without data transfer and I/O).
