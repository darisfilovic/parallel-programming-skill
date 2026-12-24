# GPU programming: directives, CUDA, HIP, OpenCL, SYCL, Kokkos, RAJA

## Contents

- [Choose the model](#choose-the-model)
- [Rules for every model](#rules-for-every-model)
- [OpenMP target](#openmp-target)
- [OpenACC](#openacc)
- [CUDA](#cuda)
- [HIP](#hip)
- [OpenCL](#opencl)
- [SYCL](#sycl)
- [Kokkos and RAJA](#kokkos-and-raja)
- [Reductions and scans](#reductions-and-scans)
- [Versions](#versions)

Whether to port at all: `gpu-design.md`. Tested here: the CUDA example, and the OpenMP example with
clang 18, both on an NVIDIA GPU. The other sections come from the documentation and were not run.

## Choose the model

| Situation | Choice |
| --- | --- |
| existing C, C++ or Fortran loops, several vendors | OpenMP target |
| Fortran or C on NVIDIA, quickest start | OpenACC with the NVIDIA HPC SDK |
| NVIDIA only, full control or CUDA libraries | CUDA, with Thrust and CUB for reductions, scans, sorts |
| existing CUDA code, AMD hardware | HIP |
| new C++ code for all vendors | Kokkos, or SYCL (first choice on Intel GPUs) |
| embedded devices, FPGAs, plain C on any vendor | OpenCL |

Follow what the project already uses, unless there is a stated reason to change.

## Rules for every model

- Check that the code runs on the device. OpenMP, OpenACC and SYCL can fall back to the CPU
  silently, and then every "GPU" time is wrong.
- Check every return code. Kernel errors arrive later, at the next synchronization.
- Keep host and device pointers apart in the names (`a_h`, `a_d`).
- Compare with the CPU result using a tolerance: the order of sums differs, and FMA is used more.
- Bounds in kernels: the global size is rounded up to a multiple of the block, so start with
  `if (i >= n) return;`. Number of blocks: `(n + block - 1) / block`.
- Swap pointers between steps instead of copying the array back.

## OpenMP target

Adapt `examples/omp-target-stencil/`.

```c
double *x = omp_target_alloc(bytes, dev), *xnew = omp_target_alloc(bytes, dev);
#pragma omp target teams distribute parallel for collapse(2) is_device_ptr(x, xnew) device(dev)
```

- `target` alone runs one thread. The work needs `teams distribute parallel for` (or `teams loop`).
- Scalars are `firstprivate` in `target`: a sum needs `reduction(+:s)`, a changed scalar
  `map(tofrom: s)`. `defaultmap(none)` forces you to write every mapping.
- C pointers need a section, `map(to: a[0:n])`. Without it, only the pointer is there.
- `target enter data map(alloc: ...)` and `exit data map(delete: ...)` for the whole run;
  `target update` for output. `map` on an array that is already present copies nothing.
- Swapping host pointers between regions works, also for mapped arrays: the runtime looks up the
  address. It fails for a pointer that itself lives on the device (`declare target`, a mapped struct
  member) and inside a region.
- Fail instead of falling back: run with `OMP_TARGET_OFFLOAD=MANDATORY` and check
  `omp_get_num_devices() > 0`, and `omp_is_initial_device()` inside a region.
- Compilers: `clang -fopenmp -fopenmp-targets=nvptx64-nvidia-cuda --offload-arch=<arch>`,
  `gcc -fopenmp -foffload=nvptx-none` (needs the offload package), `nvc -mp=gpu`,
  `icx -fiopenmp -fopenmp-targets=spir64`, `amdclang`.

## OpenACC

```c
#pragma acc enter data create(x[0:n], xnew[0:n])
#pragma acc parallel loop collapse(2) present(x, xnew)
```

- Prefer `parallel loop` to `kernels`. `kernels` lets the compiler decide, and in C it often keeps a
  loop serial because pointers may alias: use `restrict`, and read `-Minfo=accel`.
- `parallel loop` is a promise that the iterations are independent. The compiler does not check it.
- `create` for scratch arrays, `copyin` for input, `copyout` for results, `present` inside the time
  loop.
- Functions in kernels need `#pragma acc routine seq`. Shared counters need `#pragma acc atomic`.
- `async(q)` and `wait(q)` overlap work. `host_data use_device(x)` passes a device pointer to CUDA
  or MPI.
- Build: `nvc -acc -gpu=ccnative -Minfo=accel`, or `gcc -fopenacc` with the offload package.

## CUDA

Adapt `examples/cuda-stencil/`.

- Do not write reductions, scans, sorts or histograms by hand: use Thrust or CUB (CCCL).
- Block memory: `__shared__` needs `__syncthreads()` between writing and reading by other threads,
  also within one warp. Lockstep execution is not guaranteed since Volta.
- `__syncthreads()` inside a branch that not all threads take hangs or is undefined.
- Block size: a multiple of 32; start with 128 or 256 and measure.
- `cudaMemcpyAsync` is asynchronous only from pinned memory. `cudaMalloc` is slow: not in the time
  loop.
- A literal `1.0` in a `float` kernel makes the operation double, which is very slow on consumer
  cards.
- Build: CMake `project(app LANGUAGES CXX CUDA)`, set `CMAKE_CUDA_ARCHITECTURES`. CUDA 13 needs
  driver 580 or newer and supports Turing or newer cards.

## HIP

- `hipify-clang` parses the code and reports more; `hipify-perl` is a text replacement that needs no
  CUDA installation. Review the result either way.
- Do not assume 32 lanes: AMD's GCN and CDNA (Instinct) cards have 64. Use `warpSize` and 64-bit
  lane masks.
- CMake: `cmake_minimum_required(VERSION 3.21...4.0)`, `project(app LANGUAGES CXX HIP)`,
  `CMAKE_HIP_ARCHITECTURES`. AMD's guide calls `hipcc` and `FindHIP` the legacy way.

## OpenCL

- Check the error code of every call, and print `clGetProgramBuildInfo` with `CL_PROGRAM_BUILD_LOG`
  when a kernel does not build.
- The global size must be a multiple of the local size, unless non-uniform groups are supported.
- Kernels in double precision need `cl_khr_fp64`: many integrated GPUs lack it.
- `clEnqueue...` returns at once: use `clFinish` or profiling events for times.
- Create programs and kernels once. Building them takes far longer than running them.

## SYCL

```cpp
#include <sycl/sycl.hpp>
sycl::queue q{sycl::gpu_selector_v, sycl::property::queue::in_order{}};
double *x = sycl::malloc_device<double>(n, q);
q.parallel_for(sycl::range{n}, [=](sycl::id<1> i) { x[i] = 0.0; }).wait_and_throw();
```

- `gpu_selector_v` throws when there is no GPU; `default_selector_v` may choose the CPU. Print the
  device.
- With USM pointers a default queue is out of order: use `in_order` or pass events.
- Buffers write back in their destructor: close the scope before reading on the host.
- Use `sycl::reduction`. Install an async handler, or some errors never appear.
- Compilers: Intel `icpx -fsycl`, AdaptiveCpp (formerly hipSYCL).

## Kokkos and RAJA

- Kokkos: `View` picks the layout for the target, left on GPUs and right on CPUs. Never assume which
  index is contiguous, and do not pass `data()` to other code without checking.
- The host cannot read a device `View`:
  `auto h = Kokkos::create_mirror_view(v); Kokkos::deep_copy(h, v);`.
- Kernels may run asynchronously: call `Kokkos::fence()` before reading a timer.
- Views must be destroyed before `Kokkos::finalize()`: put them in an inner scope.
- Capture with `KOKKOS_LAMBDA`, and copy class members to locals first, or the kernel uses the
  host's `this`.
- One device backend and one host backend per build, for example `-DKokkos_ENABLE_CUDA=ON` and
  `-DKokkos_ENABLE_OPENMP=ON`.
- RAJA covers loops only (`RAJA::forall`, `RAJA::kernel`); memory comes from Umpire or your own
  code.

## Reductions and scans

Groups cannot wait for each other inside a kernel, so a reduction needs several passes. Use the
library: `thrust::reduce` or `cub::DeviceReduce`, rocPRIM or hipCUB, `sycl::reduction`,
`Kokkos::parallel_reduce`, or the `reduction` clause. Results differ in the last digits from run to
run unless the library promises determinism: see `global-sums.md`.

## Versions

Checked in December 2026; check again before relying on one. CUDA 13 (no `nvprof`), HPC SDK 26.11,
GCC 16 (offload to NVIDIA and AMD), Kokkos 5.3 and RAJA 2026.07 (both need C++20), SYCL 2020.
