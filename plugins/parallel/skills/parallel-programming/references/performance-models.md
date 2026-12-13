# Performance models: scaling, peak, memory, energy, data movement, network

Use these before writing parallel code, to decide whether a port is worth it, and after
measuring, to judge whether a result is plausible. Always show the formula and the numbers.

## Contents

- Scaling laws
- Theoretical peak FLOP rate
- Memory per rank and replicated data
- Energy
- Fair speedup claims
- Counting bytes: models for data structures
- Compressed sparse layouts
- Execution-Cache-Memory (ECM) model
- Network messages
- Where the book is wrong or outdated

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

## Counting bytes: models for data structures

Most kernels are memory bound, so a model that counts bytes predicts their time well enough to
choose between designs before writing them (often within 20 to 30 percent).

1. Write the kernel as pseudo-code and annotate every line with its loads, stores and flops,
   as functions of the sizes (cells, materials, filled fraction).
2. Convert to bytes with the real element sizes (8 for `double`, 4 for `int`). Count
   write-allocate for stored arrays if you compare with raw DRAM traffic.
3. Mark access as contiguous or not. A strided or indexed load uses one value per cache line:
   divide the bandwidth by up to the values per line (8 doubles in 64 bytes).
4. Time = bytes / measured STREAM bandwidth, for the core count that runs the kernel.
5. Add penalties only where they matter:
   - a rarely taken, unpredictable branch: about 15 to 20 cycles per misprediction on
     current cores, plus a missed prefetch when the branch skips loads;
   - a short inner loop of unknown length: about 20 cycles of loop overhead per exit.
   Convert cycles with the clock frequency.
6. Compare flops with the bytes (roofline, `references/performance-limits.md`) to confirm the
   kernel is memory bound; then the byte count is the model.

Worked example (book case study, numbers recomputed): 1e6 cells, 50 materials, 2 percent of
(cell, material) pairs filled, 20 GB/s for one core. Average density per cell from `rho` and
`vf`:

- full matrix: 2 x 8 B x 5e7 = 800 MB, plus `V` and the result (16 to 24 MB): about 41 ms;
- compressed: 1e6 filled pairs x 16 B = 16 MB, 4 MB of `int` offsets, plus `V` and the result:
  about 40 MB, about 2 ms: 20x faster. For `rho`, `vf`, `matid` and offsets it needs about
  24 MB instead of 800 MB.
- Adding `if (vf > 0)` to the full matrix loop does not fix it: all 400 MB of `vf` must still
  be read to evaluate the test, hardware prefetchers usually stream the skipped `rho` lines
  anyway, and the rarely taken branch adds mispredictions and blocks vectorization. Even a
  perfect skip of `rho` saves at most about 2x, against 20x for the compressed layout. Change
  the data structure instead.

## Compressed sparse layouts

Use them when most entries of a logically dense 2D array are zero (materials per cell, species
per point, sparse matrices). They save memory and bandwidth at the cost of more complex code.

- **Cell-centric (CSR-like)**: an offset array of `ncells + 1` entries, then the non-zero
  entries of each cell stored contiguously (`matid`, state values). Pure cells can keep their
  values in plain cell arrays, with the mixed entries in a separate list. Best for loops with
  cells outside and materials inside.
- **Material-centric subsets**: per material, the list of cells that contain it
  (`subset2mesh`) and the inverse map (`mesh2subset`, -1 where absent), with state arrays per
  subset. Best for loops with materials outside.
- Match the layout to the dominant loop order; one kernel often prefers one layout and another
  kernel the other. Model both kernels before choosing.
- Keep spare capacity at the end of the entry arrays to add entries in place, and reorder them
  back to contiguous order periodically, so traversal stays sequential.

## Execution-Cache-Memory (ECM) model

The ECM model (Treibig and Hager) refines the bandwidth model for streaming kernels on one core:
it counts cache lines and the cycles to move them between each pair of levels, plus the
in-core time, and adds the transfers that cannot overlap.

- Notation: `{T_OL || T_nOL | T_L1L2 | T_L2L3 | T_L3Mem}` cycles per unit of work (for
  example 8 iterations, one cache line of doubles); the prediction for data in level k sums
  `T_nOL` and the transfers up to k, then takes the maximum with `T_OL`.
- Its lesson: discrete hardware limits (load/store ports, address units, cache-to-cache bus
  width, write-allocate and eviction) add cycles per line; a kernel can be slower than the
  STREAM figure predicts, and the same code differs between CPU generations.
- Tools: Kerncraft builds ECM and roofline models from loop source; OSACA (0.7, 2025) and
  `llvm-mca` predict in-core throughput from assembly (Intel IACA, which Kerncraft used, is end
  of life); `likwid-bench` measures the transfer rates. Untested here.

## Network messages

- Time for one message: `T = latency + bytes / bandwidth`. Keep units straight: 1 KB at 1 GB/s
  is 1 microsecond, 1 MB at 1 GB/s is 1 millisecond.
- Current HPC networks (InfiniBand NDR at 400 Gb/s, about 50 GB/s per port, XDR at 800 Gb/s,
  HPE Slingshot) have MPI small-message latency of roughly 1 to 2 microseconds. Measure on the
  target with the OSU micro-benchmarks (`osu_latency`, `osu_bw`, `osu_allreduce`) instead of
  quoting vendor figures.
- Small messages are latency bound: a 16 KB halo at 1.5 us latency and 25 GB/s takes
  1.5 + 0.64 = 2.1 us, so sending fewer, larger messages helps only when latency dominates the
  communication time and communication matters for the run.
- A tree or recursive-doubling reduction over p ranks needs about `log2(p)` latency-bound
  steps: about 15 us at 1024 ranks with 1.5 us latency. Every rank waits for the slowest one,
  so load imbalance adds to it.
- Compare communication with computation per step before optimizing it: microseconds against
  milliseconds of compute is noise.

## Where the book is wrong or outdated

- Network example: it gives 8 KB at 1 GB/s as 8 ms and the rule "1 MB takes 1 s, 1 KB takes
  1 ms". Both are 1000 times too slow: 8 KB takes 8 us, 1 MB about 1 ms. Its 5 us latency
  and 1 GB/s bandwidth are also old; measure the current network.
- The HPCC latency and bandwidth result pages it cites are historic; use OSU micro-benchmarks
  on the target system.
- Multi-material case study: the text lists the missed-prefetch cost once as 16 cycles, but its
  67.2 ms result needs 112; the loop penalty is written `20/2.7e6` where 2.7 GHz means
  `20/2.7e9` s.
- ECM: IACA is end of life; use OSACA or `llvm-mca` for the in-core part.
