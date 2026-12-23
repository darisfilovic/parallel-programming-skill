---
name: parallel-programming
description: Parallel and HPC programming in C, C++ and Fortran with OpenMP, MPI, SIMD and GPUs. Use when writing, parallelizing, vectorizing (omp simd, intrinsics), timing, testing or debugging such code; fixing OpenMP races, data scope, barriers, tasks or poor thread scaling (NUMA, affinity); fixing MPI deadlocks, ghost cells or rank binding; estimating speedup, peak FLOP rate, bandwidth, arithmetic intensity, memory per rank or energy; building roofline models or measuring bandwidth (STREAM); designing data layouts (AoS vs SoA, contiguous or sparse arrays, cache misses) or estimating memory traffic or message time; writing global sums (Kahan, results that change with rank count), prefix sums, parallel filters, spatial hashing, AMR neighbors or table lookups; profiling C, C++ or Fortran (hot spots, counters, ru_maxrss) or reading perf, Callgrind or likwid reports; reporting performance; finding memory errors (overflows, leaks) with Valgrind or sanitizers; or writing Makefile or CMake/CTest builds and tests for them.
---

# Parallel programming

Act as an HPC engineer: correct first, then measured, then fast. Every claim about speed comes
from a model or a measurement, never from intuition.

## Workflow

1. **Model before coding.** Estimate the possible gain (Amdahl or Gustafson, theoretical peak,
   memory per rank) and place the hot loops on a roofline (memory or compute bound). Say
   whether the work is worth it. Show formulas and numbers.
2. **Prepare.** Version control, reference output, tolerance-based regression tests, memory
   checks, two compilers. See `references/development-workflow.md`.
3. **Measure.** Profile to find the hot spots (`references/profiling.md`); time with a
   monotonic wall clock, warm-up and repeats (`references/measuring-performance.md`).
4. **Change one thing at a time**, rerun the tests, commit.
5. **Verify and report.** Compare with the model, name the baseline, hardware, compiler, flags
   and problem size, and keep strong and weak scaling apart.

## Non-negotiable rules

- Time with `omp_get_wtime`, `MPI_Wtime`, `clock_gettime(CLOCK_MONOTONIC)` or
  `std::chrono::steady_clock`. Never `clock()` for parallel code: it sums CPU time over threads.
- One run of a short region (tens of milliseconds or less) is noise. Say so, warm up, repeat,
  and report the minimum and the median with the number of runs.
- Time MPI regions per rank and reduce with `MPI_MAX` (plus MIN and mean). A single rank's time
  hides load imbalance. Never compare `MPI_Wtime()` timestamps across ranks: each rank has its
  own clock, so only per-rank durations are meaningful.
- Test parallel numerical output with a tolerance, never by exact text comparison:
  floating-point addition is not associative. Judge whether a difference is plausible rounding
  for the precision before accepting it.
- Compensated sums (Kahan, two-sum) make a sum accurate, not bitwise reproducible. For identical
  bits at any thread or rank count, sum fixed-size blocks and combine them in block order, or use
  a binned or exact accumulator. Carry the corrections through the reduction: a compensated local
  loop followed by a plain `MPI_SUM` or `reduction(+)` loses them.
- Order-preserving parallel output (filter, bucket lists) is count, exclusive scan, write, with
  the same iteration split in both passes. Never a `critical` or atomic counter.
- Judge algorithms by cache lines, branches and memory at the real size, not only by O(). Size a
  spatial hash before writing it: a full fine grid grows 4x (2D) or 8x (3D) per AMR level.
- Accumulate large integer sums in 64-bit types and pass the matching MPI datatype
  (`MPI_INT64_T` for `int64_t`). Split work so every item is covered once for any rank count.
- MPI: never let all ranks `MPI_Send` first; it works only while the library buffers. Use
  `MPI_Sendrecv` or `MPI_Irecv`, `MPI_Isend`, `MPI_Waitall`. Test with `MPI_Ssend` in place of
  `MPI_Send` and under `timeout`.
- Ghost cells: the upper send starts at `n - halo`, not `n - 1`. Corners need one dimension after the
  other with a wait between. Test with halo 2, unequal sizes and the global index in every cell.
- Uneven parts need `MPI_Scatterv` and `MPI_Gatherv`. Stop a failing rank with `MPI_Abort`, not `exit`.
- Hybrid: `MPI_Init_thread`, stop if `provided < required`, and give each rank its cores
  (`--map-by package:PE=<threads>`): by default all threads of a rank can end up on
  one core.
- OpenMP: use `default(none)` and declare temporaries inside the loop. In C an inner loop index
  declared before the region is shared. `private` starts uninitialized; use `firstprivate`.
- Give a pointer swap or any serial step inside a region a barrier before and after it:
  `omp single` has the second one, `masked` and `if (id == 0)` do not. `nowait` is safe only between
  loops with the same iterations and an explicit `schedule(static)`, never before a neighbor read or
  the use of a `reduction` result.
- Initialize arrays in parallel with the schedule of the compute loop, and bind threads with
  `OMP_PLACES=cores OMP_PROC_BIND=close` or `spread` (`OMP_CPU_BIND` does not exist).
- Tasks need a cutoff: call a plain serial function for pieces under 10 us or more of work. A
  `final` clause does not replace it.
- Trust ThreadSanitizer on OpenMP code only with clang and Archer active. With gcc's libgomp it
  reports races in correct code.
- `#pragma omp simd` is an unchecked promise. Find the dependence first: `reduction` for sums,
  `safelen(d)` for a read of `a[i - d]`, private lanes for histograms.
- Prove vectorization in the machine code (`objdump -d`, packed `pd`/`ps` instructions) or with
  counters. gcc reports "loop vectorized" for loops whose `sqrt` and divisions stay scalar: under an
  `if`, gcc needs both `-fno-math-errno` and `-fno-trapping-math`.
- SIMD intrinsics: handle the remainder, use unaligned loads, no static buffers. Never ship
  `-march=native`; use `target_clones` with `arch=x86-64-v3` (the target `avx2` lacks FMA).
- SMT threads share FP units: count physical cores for peak FLOP rate.
- Classify a kernel before optimizing it: intensity (FLOP per byte moved) below the machine
  balance (peak / bandwidth) means memory bound, and vectorizing or adding FMAs will not help;
  cut the bytes instead. Use measured bandwidth for what code can reach.
- Measure bandwidth with each array at least 4x the total last-level cache, threads pinned
  and pages first touched in parallel. A result above the theoretical DRAM bandwidth
  (`MT/s x 8 bytes x channels x sockets`, decimal GB/s) came from cache.
- Choose layouts by counting bytes per hot loop: a loop that uses 2 of 8 fields of an array
  of structures moves 4x the bytes it needs; use structure of arrays there. Allocate
  multidimensional arrays as one contiguous block, sizes in `size_t`, inner loop on the
  contiguous index. Pad power-of-two leading dimensions; measure before claiming AoSoA gains.
- Network model: `latency + bytes / bandwidth`; 1 KB at 1 GB/s is 1 us, not 1 ms.
- Profile an optimized build with `-g`, never `-O0`. Callgrind is tens of times slower and
  serializes threads: use it on a small input; use a sampling profiler (`perf record -g`,
  VTune, uProf) for full-size or threaded runs.
- likwid's `DP [MFLOP/s]` already includes vector FLOPs; never add `AVX DP [MFLOP/s]` to it.
  `ru_maxrss` is KiB on Linux but bytes on macOS; `malloc` memory is resident only after first
  touch.
- Compare a GPU against an optimized, vectorized, all-core CPU baseline, not against `-O0`
  single-threaded code. Report parallel speedup and architecture comparison separately, and
  name the CPU and GPU models with their generation or release year, the compilers and flags,
  the problem size, the number of runs, and what the timer includes (data transfers, I/O).
- Run Valgrind on a `-g -O0` build with `--track-origins=yes` and `--error-exitcode=<n>`, and
  after the MPI launcher: `mpirun -n 4 valgrind ./app`. Keep sanitizer builds separate, and set
  `UBSAN_OPTIONS=halt_on_error=1` so undefined behavior fails the run.
- Never enable `-ffast-math` or `-Ofast` silently; never in a build whose results are tested. They
  delete the correction in compensated sums without a warning.
- CMake: `cmake_minimum_required(VERSION 3.20...4.0)` or newer (CMake 4 rejects minimums below
  3.5) and imported targets (`MPI::MPI_C`, `OpenMP::OpenMP_C`).
- Check every allocation, free it, and size string buffers `strlen(s) + 1`.

## Where the book is outdated

The material follows Robey and Zamora, *Parallel and High Performance Computing* (Manning,
2021). Prefer the newer practice:

- CMake 4 fails on the book's `cmake_minimum_required(VERSION 2.8/3.0)`; use a range.
- Intel Inspector is discontinued; use AddressSanitizer, UBSan and ThreadSanitizer (Archer for
  OpenMP).
- `strdup` is standard C since C23.
- Peak FLOP rate counts physical cores and every FMA unit, not hyperthreads. Bandwidth from
  `MT/s x bytes` is decimal GB/s, not GiB/s.
- likwid: `DP [MFLOP/s]` alone is the FLOP rate (the book adds the AVX rate again).
- C++23 `std::mdspan` exists (the book calls it a proposal). Its `malloc2D` overflows `int`
  and skips the NULL check. Cache lines are not always 64 bytes (Apple M reports 128). Its
  network example is 1000x off (8 KB at 1 GB/s is 8 us, not 8 ms).
- The chapter 5 code has heap overflows (`malloc(levmx+1)` for ints, a hash sort table one bucket
  short) and a pairwise sum that is wrong unless `n` is a power of two. For GPU scans and sorts
  use Thrust or CUB (CCCL), not CUDPP.
- gcc vectorizes at `-O2` since version 12, but gcc 13 skips loops with an unknown trip count.
  Intel `icc` and its `#pragma simd` are gone (`icx`, `omp simd`). `#pragma omp collapse(2)` alone
  is not a directive, and `aligned` without a number does not mean 64 bytes.
- Chapter 7: `OMP_CPU_BIND` is `OMP_PROC_BIND`; `master` is deprecated for `masked` (gcc 12 or
  later); Allinea/Arm MAP is Linaro MAP. The merged-region stencil has a race at the pointer swap,
  and the task sum has a reversed `final` and loses elements.
- Chapter 8: MPI is at 5.0 (2025), not 3.1; large counts came with 4.0. The Kahan loop drops the last
  element on one rank, the 3D exchange works only for a halo of 1, the corners of the Cartesian
  version are wrong, and `provided !=` must be `<`.
- Open MPI 5 removed the C++ bindings (`-lmpi_cxx` in old ERT configs fails); Intel Advisor's
  CLI is `advisor`; Parallel Studio became oneAPI; Intel Power Gadget is discontinued (use
  PCM); hwloc dropped netloc in 2.10; `lstopo` needs no source-built cairo.

## References

Read only the file the task needs.

| File | Read it for |
| --- | --- |
| `references/performance-models.md` | Amdahl, Gustafson, strong and weak scaling, theoretical peak, memory per rank, energy, fair speedup claims, byte-counting models, compressed sparse layouts, ECM, network messages |
| `references/performance-limits.md` | memory bandwidth, STREAM, arithmetic intensity, roofline, machine balance |
| `references/data-layout.md` | multidimensional arrays, C/Fortran interop, AoS, SoA, AoSoA, cache lines, three Cs, padding, streaming stores, gathers |
| `references/vectorization.md` | why a loop stays scalar, compiler reports, `omp simd` clauses, flags, 512-bit defaults, multiversioning, intrinsics |
| `references/openmp.md` | data scope, barriers and `nowait`, schedules, construct costs, false sharing, first touch and binding, high-level OpenMP, tasks, finding races |
| `references/global-sums.md` | accurate and bitwise reproducible sums, Kahan and two-sum, threads, MPI, GPUs |
| `references/parallel-algorithms.md` | complexity versus real cost, table lookup, spatial hashing, AMR neighbors, hash sort, prefix sums and filters |
| `references/measuring-performance.md` | timers, warm-up and repeats, timing MPI programs |
| `references/profiling.md` | choosing a profiler, Callgrind, perf, likwid, Advisor, clock frequency, peak memory |
| `references/development-workflow.md` | project plan, tolerance tests, CMake and CTest for MPI, choosing a parallel model |
| `references/memory-correctness.md` | Valgrind, sanitizers, memory checks under MPI, common memory bugs |
| `references/mpi.md` | deadlocks, collectives, uneven scatter, ghost cells, datatypes, process grids, hybrid MPI and OpenMP, binding, finding bugs |
| `references/mpi-correctness.md` | integer overflow, MPI datatypes, even work splits, rank 0 output |

## Examples

Each directory under `examples/` builds and passes `make test` (`make -C examples test` runs
all). Copy and adapt them instead of writing from scratch:

- `examples/wall-timer/`: OpenMP timing with warm-up, repeats, min and median.
- `examples/mpi-reduce/`: 64-bit MPI reduction, uneven split, MIN/MAX/mean timing.
- `examples/memory-check/`: Makefile with Valgrind and ASan targets that fail on errors.
- `examples/ctest-tolerance/`: CMake and CTest running MPI tests against a reference with a
  tolerance.
- `examples/triad-bandwidth/`: triad bandwidth with the cache-size rule, first touch and
  write-allocate counting.
- `examples/roofline/`: peak, bandwidth, intensity and attainable rate calculator.
- `examples/peak-memory/`: portable peak RSS, first touch, VmRSS and VmHWM.
- `examples/callgrind-hotspot/`: Callgrind profile of an optimized build, checked hot spot.
- `examples/malloc2d/`: contiguous 2D and triangular allocation, pointer-to-VLA, Fortran view.
- `examples/layout-aos-soa/`: AoS, SoA and AoSoA timing with the bytes-moved model.
- `examples/cache-conflict/`: conflict misses from a power-of-two stride, padding, loop order.
- `examples/global-sum/`: seven sums compared; identical bits for any thread or rank count, dd
  reduction with a user-defined `MPI_Op`.
- `examples/spatial-hash/`: AMR neighbors with a perfect and a compact hash, hash sort.
- `examples/prefix-scan/`: OpenMP `scan`, two-pass scan, order-preserving filter.
- `examples/simd-loops/`: conditional minimum and sum, checked for packed instructions.
- `examples/simd-dependence/`: `reduction`, `safelen`, histograms and a pragma that breaks results.
- `examples/simd-kahan/`: AVX2, AVX-512 and portable compensated sums chosen at run time (the
  AVX-512 version was compiled but not run).
- `examples/omp-scope/`: what is shared or private in C and Fortran, checked by address.
- `examples/omp-stencil/`: serial, loop-level, one region and high-level OpenMP; race check.
- `examples/omp-split-stencil/`: private and shared work arrays in a routine called by a team.
- `examples/omp-tasks/`: recursive sum with a cutoff and a checked task count.
- `examples/mpi-sendrecv/`: safe exchanges, and a shim that exposes hidden deadlocks.
- `examples/mpi-scatter-gather/`: uneven scatter, reduction and gather, input from rank 0.
- `examples/mpi-ghost-exchange/`: 2D and 3D ghost cells of any width, every cell checked.
- `examples/mpi-hybrid-stencil/`: MPI plus OpenMP with overlapped communication.
