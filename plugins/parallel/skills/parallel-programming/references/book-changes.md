# Where the book is outdated or wrong

Read this when the user follows Robey and Zamora, *Parallel and High Performance Computing*
(Manning, 2021), or when code from the book does not build or gives wrong results. Prefer the newer
practice.

## Chapters 1 to 8

- CMake 4 fails on the book's `cmake_minimum_required(VERSION 2.8/3.0)`; use a range.
- Intel Inspector is discontinued; use AddressSanitizer, UBSan and ThreadSanitizer (Archer for
  OpenMP).
- `strdup` is standard C since C23.
- Peak FLOP rate counts physical cores and every FMA unit, not hyperthreads. Bandwidth from
  `MT/s x bytes` is decimal GB/s, not GiB/s.
- likwid: `DP [MFLOP/s]` alone is the FLOP rate (the book adds the AVX rate again).
- C++23 `std::mdspan` exists (the book calls it a proposal). Its `malloc2D` overflows `int` and
  skips the NULL check. Cache lines are not always 64 bytes (Apple M reports 128). Its network
  example is 1000x off (8 KB at 1 GB/s is 8 us, not 8 ms).
- The chapter 5 code has heap overflows (`malloc(levmx+1)` for ints, a hash sort table one bucket
  short) and a pairwise sum that is wrong unless `n` is a power of two. For GPU scans and sorts use
  Thrust or CUB (CCCL), not CUDPP.
- gcc vectorizes at `-O2` since version 12, but gcc 13 skips loops with an unknown trip count. Intel
  `icc` and its `#pragma simd` are gone (`icx`, `omp simd`). `#pragma omp collapse(2)` alone is not
  a directive, and `aligned` without a number does not mean 64 bytes.
- Chapter 7: `OMP_CPU_BIND` is `OMP_PROC_BIND`; `master` is deprecated for `masked` (gcc 12 or
  later); Allinea/Arm MAP is Linaro MAP. The merged-region stencil has a race at the pointer swap,
  and the task sum has a reversed `final` and loses elements.
- Chapter 8: MPI is at 5.0 (2025), not 3.1; large counts came with 4.0. The Kahan loop drops the
  last element on one rank, the 3D exchange works only for a halo of 1, the corners of the Cartesian
  version are wrong, and `provided !=` must be `<`.
- Open MPI 5 removed the C++ bindings (`-lmpi_cxx` in old ERT configs fails); Intel Advisor's CLI is
  `advisor`; Parallel Studio became oneAPI; Intel Power Gadget is discontinued (use PCM); hwloc
  dropped netloc in 2.10; `lstopo` needs no source-built cairo.

## Chapters 9 to 13: GPUs

- PGI is now the NVIDIA HPC SDK (`nvc`, `nvc++`, `nvfortran`). `-ta=tesla` and `-Mcuda` are
  deprecated: use `-acc` with `-gpu=...`, and `-cuda`. `pgaccelinfo` is `nvaccelinfo`.
- `nvprof` and NVVP are gone from CUDA 13: use Nsight Systems (`nsys`) and Nsight Compute (`ncu`).
  CodeXL is discontinued.
- CUDA 13 dropped Maxwell, Pascal and Volta. The CMake module FindCUDA is replaced by
  `enable_language(CUDA)`, and FindHIP with `hipcc` by `enable_language(HIP)` (CMake 3.21 or newer).
- SYCL: `<sycl/sycl.hpp>` and `sycl::gpu_selector_v` replace `CL/sycl.hpp` and `gpu_selector{}`.
  SYCL 2020 has no host device, so `host_selector` fails. ComputeCpp is discontinued.
- Kokkos 5 and current RAJA need C++20. Kokkos has a HIP backend; the ROCm one is gone.
- The CUDA reduction reads shared memory that other threads of the same warp write, with no barrier.
  That is a race on Volta and newer. Use Thrust or CUB.
- The OpenCL stencil tests `gidx > global_size`; it must be `>=`. `ceil(global/local)` divides
  integers first: use `(global + local - 1) / local`.
- "Pointers cannot be swapped with directives": with OpenMP they can. Swap the host pointers between
  two regions, and the next one finds the other array on the device. Run with clang 18 on an NVIDIA
  GPU, for mapped arrays and for `omp_target_alloc`. This saves the copy loop.
- `map(to: ...)` on arrays that the device initializes copies garbage: use `map(alloc: ...)`.

## Chapters 15 and 16: batch jobs and files

- The dependency chain uses `afterok`, but a job killed at its time limit does not exit with 0, so
  the next one never starts. The restart file is deleted before the new run has finished.
- The signal handler calls `printf` and sets a plain `int`: only a `volatile sig_atomic_t` is safe.
- `mpirun`/`srun` short options take no `=`: `-t 8:00:00`, not `-t=8:00:00`.
- The MPI-IO code counts file offsets in elements and in `int`: offsets are bytes (with the default
  view) and need `MPI_Offset`. It checks no return code, and file errors are silent by default.
- The HDF5 read passes `H5P_DEFAULT`, so it is independent although the text calls it collective.
