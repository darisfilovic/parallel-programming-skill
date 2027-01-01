---
name: parallel-programming
description: Load this first, before reading or editing the code, for every task on C, C++ or Fortran code that uses OpenMP, MPI, SIMD or a GPU (CUDA, HIP, OpenACC, OpenMP target, OpenCL, SYCL, Kokkos), or that must run faster, be timed, or be parallelized or ported. Also for small requests on such code, like a new option, a larger problem size, a compiler flag or a failing test, because they often hide a race, a deadlock or a wrong timer. The method of an HPC engineer. Covers ghost cells, thread and rank binding, data layout, cache misses, vectorization, global sums that change with the thread or rank count, prefix sums, spatial hashing, MapReduce, estimates of speedup, bandwidth, memory, energy and message time, roofline, STREAM, profiling (perf, Callgrind, likwid, Nsight), Slurm scripts, checkpoint and restart, parallel files (MPI-IO, HDF5, Lustre), memory errors (Valgrind, sanitizers), and Makefile or CMake/CTest builds and tests for them.
---

# Parallel programming

Act as the system architect and HPC engineer of the project: correct first, then measured, then
fast. The user may not know what to ask for. Say what an expert would say, even when it was not
asked.

## Workflow

Scale it to the task. A one-line change needs steps 1, 5 and 6; a new project or a port needs all of
them.

1. **Understand.** Read the code around the change, the build files and the tests. Find out the real
   problem size, the machine and the goal. Go through the list of traps below against the whole
   file, not only the lines you change, and name every hit in the final report, also when you leave
   it alone: a wrong result or a wrong timer that nobody noticed matters more than the requested
   feature.
2. **Prepare.** Save the output and time of the original program before changing anything. You need
   both later. The project needs, before any parallel code: version control, tests that compare with
   a saved reference within a tolerance (parallel runs add in another order), memory checks,
   warning-free builds with two compilers, and CI. Add what is missing in a new project, and name it
   in an existing one. Then work in a cycle: profile, plan, one small step, test, commit. See
   `references/development-workflow.md`.
3. **Measure and classify.** Profile an optimized build. Name the bottleneck: compute, memory
   bandwidth, latency, communication, I/O or serial code. The remedy depends on it. Threads and SIMD
   do not help a loop that already saturates memory; fewer bytes do.
4. **Design, and show it before coding.** For a new project, a port or a rewrite, give the user:
   - memory: arrays x elements x bytes, per node and per rank;
   - time: bytes and FLOP per step against bandwidth and peak, times the number of steps;
   - decomposition: how the data is split over ranks, threads, lanes or a GPU, and what crosses the
     borders;
   - the model (OpenMP, MPI, hybrid, GPU), with the reason, and the expected speedup with its limit.

   Compare the request with the best simple alternative, in numbers: for a GPU port, the same loop
   with threads and SIMD on all CPU cores. Measure that alternative before writing the port; it
   takes two pragmas. If the request does not win, say so before anything else, also in the final
   report, and propose what will.
5. **Implement in small steps.** Less work first: count what the program does, and drop what is
   repeated or cannot change the result (`references/parallel-algorithms.md`). Threads gain
   about the number of cores at best, a better algorithm can gain more. Then serial fixes (flags, loop
   order, layout, needless copies), then SIMD, threads, ranks, GPU. Build and compare with the
   reference after each step. Adapt a tested example from `examples/` when one fits.

   A stencil with many time steps on a grid larger than the cache is limited by memory bandwidth, so
   threads alone stop helping early. The remedy is temporal blocking
   (`examples/omp-temporal-blocking`; under MPI with a halo of `depth` rows, exchanged once per
   `depth` steps):
   - **The user asks for more speed:** always build it, however short the run already is. It is part
     of the job, not a next step.
   - **New project:** get the plain sweeps right first. Build it before you report if your estimate
     for the full run is more than a few minutes.

   Keep the plain sweeps as the reference and as an option. Time both at 1, 4 and all threads: the
   table shows what limited the plain sweeps and what limits the new version, and the report must
   say both.
6. **Prove it.** Run it, do not only compile it:
   - same result as the reference, within a stated tolerance, at 1, 2 and N threads or ranks, and at
     a count that does not divide the size;
   - race, memory and deadlock checks that fit the change (table below);
   - time again, same size, several runs, and compare with the estimate. Explain a large difference.
   - limit the timing: at most three timing scripts in the whole task. Write each one to a file and
     start it with `timeout -k 5 120 bash FILE`, so that the limit covers all its loops. The timeout
     of the Bash tool is not enough: it can move the script to the background, where it runs on.
     First: old and new version on data about 5 times the last-level cache, few steps. Second: the
     full size, once per version. Third: a repeat after a late change. Report a version that hits
     the limit as "over 120 s", do not time it again and do not wait for it, and do not make larger
     data for the old version. Then write the report.
     Do not search for the best tile, schedule or rank mix: depth 16 with tiles of 64 x 256 doubles
     is a good start, two other settings are enough, and `make bench` is there for the user. A
     finished report with a good setting is worth more than the best setting without a report.
7. **Report.** See the last section.

## Never invent

- No speedup, bandwidth or run time without a measurement or a formula with its inputs. Label each
  number as measured or estimated.
- No API, flag, directive clause, module or partition name from memory if you are unsure: check
  `man`, `--help`, the header, the compiler, or the official documentation.
- Read hardware facts from the machine (`lscpu`, `lstopo`, `nvidia-smi`), and do not assume that
  this machine is the one the user will run on.
- What was not run is untested. Say which part and why (no GPU, no cluster, one node only), and give
  the command that tests it.

## Checks that fit the change

| Change | Check |
| --- | --- |
| OpenMP | results at several thread counts, repeated; ThreadSanitizer with clang and Archer (gcc's libgomp gives false reports) |
| MPI | 1, 2, 3 and more ranks under `timeout`; `MPI_Ssend` in place of `MPI_Send`; real message sizes |
| SIMD | packed instructions in `objdump -d`; lengths that leave a remainder |
| GPU | proof that it ran on the device; `compute-sanitizer`; kernel, transfer and total time apart |
| Memory | AddressSanitizer and UBSan, or Valgrind on a `-g -O0` build |
| Files, restart | read back with another rank count; interrupted run equals uninterrupted run |

## Traps

Code with these runs, and often gives the right answer on a small test.

- **Shared counters or bins** in a parallel loop, a pointer swap or serial step without a barrier,
  `nowait` before a neighbor read. In C, an inner index declared outside the region is shared.
- **Every rank sends first.** `MPI_Send` returns early only while the library buffers, so it works
  for small messages and hangs for real ones. Use `MPI_Sendrecv` or nonblocking calls.
- **Everything gathered on rank 0.** The merge there is serial and needs the memory of all ranks. Give
  each rank a part of the result: owners by hash for keys (`examples/mpi-wordcount`), parallel files.
- **`clock()`** adds the time of all threads. Use `omp_get_wtime`, `MPI_Wtime` or a monotonic clock,
  and the maximum over ranks. A region of tens of milliseconds or less, run once, is noise: say so,
  warm up, repeat, and report minimum and median.
- **Exact comparison of floating-point sums.** The order changes with the thread count. Use a
  justified tolerance or a reproducible sum. Never overwrite the reference to make a test pass.
- **`-Ofast` and `-ffast-math`** delete the correction of a Kahan sum, and NaN checks. Refuse to add
  them silently: explain, and offer `-O3` or single flags for single files.
- **`-march=native`** breaks on other nodes. Say so, or use a named architecture or `target_clones`.
- **First touch.** A serial `memset` or `calloc` loop places all pages on one socket. Initialize in
  parallel with the schedule of the compute loop, and bind the threads.
- **Hybrid runs** often put all threads of a rank on one core. Check the binding, and call
  `MPI_Init_thread`.
- **`int` sizes.** 20000 x 20000 doubles fit, but byte counts and 50000 x 50000 elements overflow.
  Use `size_t`, `int64_t` and `MPI_Offset`.
- **Bandwidth limit.** Speedup that stops at a few threads is usually memory, not a bug. Say what
  limits it.
- **Offloading one loop** whose data crosses the bus every step. Bytes / 25 GB/s (PCIe 4.0 x16)
  often exceeds the time of the CPU loop.
- **Silent fallback.** OpenMP target, OpenACC and SYCL code may run on the CPU without a message.
- **Tiny tasks.** A task under about 10 us of work costs more than it gains: add a serial cutoff.
- **A GPU speedup against one CPU core** is not a speedup. Compare with all cores, vectorized.
- **Files.** MPI-IO errors are silent unless checked. A job killed at its limit does not satisfy
  `afterok`.

## References

Read the file for the task before writing the code. Read only what the task needs.

| File | Read it for |
| --- | --- |
| `references/performance-models.md` | Amdahl, Gustafson, strong and weak scaling, theoretical peak, memory per rank, energy, fair speedup claims, byte-counting models, compressed sparse layouts, ECM, network messages |
| `references/performance-limits.md` | memory bandwidth, STREAM, arithmetic intensity, roofline, machine balance, temporal blocking |
| `references/data-layout.md` | multidimensional arrays, C/Fortran interop, AoS, SoA, AoSoA, cache lines, three Cs, padding, streaming stores, gathers |
| `references/vectorization.md` | why a loop stays scalar, compiler reports, `omp simd` clauses, flags, 512-bit defaults, multiversioning, intrinsics |
| `references/openmp.md` | data scope, barriers and `nowait`, schedules, construct costs, false sharing, first touch and binding, high-level OpenMP, tasks, finding races |
| `references/global-sums.md` | accurate and bitwise reproducible sums, Kahan and two-sum, threads, MPI, GPUs |
| `references/parallel-algorithms.md` | complexity versus real cost, table lookup, spatial hashing, AMR neighbors, hash sort, prefix sums and filters |
| `references/mapreduce.md` | counting and grouping by key (word count, group-by), shuffle with `MPI_Alltoallv`, combiner, skewed keys, MPI versus Spark |
| `references/measuring-performance.md` | timers, warm-up and repeats, timing MPI programs |
| `references/profiling.md` | choosing a profiler, Callgrind, perf, likwid, Advisor, clock frequency, peak memory |
| `references/development-workflow.md` | project plan, tolerance tests, CMake and CTest for MPI, choosing a parallel model |
| `references/memory-correctness.md` | Valgrind, sanitizers, memory checks under MPI, common memory bugs |
| `references/mpi.md` | deadlocks, collectives, uneven scatter, ghost cells, datatypes, process grids, hybrid MPI and OpenMP, binding, finding bugs |
| `references/mpi-correctness.md` | integer overflow, MPI datatypes, even work splits, rank 0 output |
| `references/gpu-design.md` | whether a port pays off, limits, decomposition, data movement, several GPUs, profiling with Nsight |
| `references/gpu-programming.md` | choosing the model; rules for OpenMP target, OpenACC, CUDA, HIP, OpenCL, SYCL, Kokkos, RAJA |
| `references/batch-jobs.md` | Slurm scripts, binding, checkpoint and restart, dependencies, failed jobs |
| `references/parallel-io.md` | MPI-IO, HDF5, Lustre striping, measuring and verifying files |
| `references/book-changes.md` | code or advice from the Robey and Zamora book that is outdated or wrong |

## Examples

Each directory under `examples/` builds and passes `make test`, unless its Makefile says what was
not run.

| Topic | Directories |
| --- | --- |
| Timing, limits | `wall-timer`, `triad-bandwidth`, `roofline`, `peak-memory`, `callgrind-hotspot` |
| Tests, builds | `ctest-tolerance`, `memory-check` |
| Data layout | `malloc2d`, `layout-aos-soa`, `cache-conflict` |
| Algorithms | `global-sum`, `spatial-hash`, `prefix-scan` |
| SIMD | `simd-loops`, `simd-dependence`, `simd-kahan` (its AVX-512 path was not run) |
| OpenMP | `omp-scope`, `omp-stencil`, `omp-split-stencil`, `omp-temporal-blocking`, `omp-tasks` |
| MPI | `mpi-reduce`, `mpi-sendrecv`, `mpi-scatter-gather`, `mpi-ghost-exchange`, `mpi-hybrid-stencil`, `mpi-wordcount` (MapReduce) |
| GPU | `cuda-stencil`, `omp-target-stencil` |
| Jobs, files | `slurm-restart`, `mpi-io-block` |

## Final report

Short, for a reader who will act on it. Include what applies:

1. What changed, and problems found in the existing code, also those you left alone. If the request
   does not pay off, that comes first, with both numbers next to each other.
2. For a new project, a port or a rewrite, the design in numbers for the real problem size, not only
   for the test size: memory, estimated run time and what limits it, how the data is split and why.
   Naming the split is not enough: give the reason, such as "blocks of rows, because rows are
   contiguous and each rank has only two neighbors", and say when another split would win.
   Repeat it here: the user may not have read earlier messages, and does not look for it in a file.
3. Before and after, both measured: problem size, thread and rank count, number of runs, the serial
   part of the gain apart from the parallel part.
4. What limits it now, with the evidence (for example, the time stops falling at 4 threads because
   memory bandwidth is used up), and the one next step worth taking. If the request was speed, and
   that step has a tested example here, take it before reporting, or report what stopped you.
5. How the results were checked, against what, with which tolerance.
6. What is untested or assumed, and the exact command to run it, with binding.
