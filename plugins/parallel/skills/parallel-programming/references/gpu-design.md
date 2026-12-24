# GPU design: is it worth it, and how to plan it

## Contents

- [Decide before porting](#decide-before-porting)
- [Limits to compute first](#limits-to-compute-first)
- [What suits a GPU](#what-suits-a-gpu)
- [Plan the decomposition](#plan-the-decomposition)
- [Data movement](#data-movement)
- [Several GPUs and MPI](#several-gpus-and-mpi)
- [Order of a port](#order-of-a-port)
- [Profiling](#profiling)
- [Energy and fair comparisons](#energy-and-fair-comparisons)

Writing the kernels: `gpu-programming.md`. Roofline: `performance-limits.md`.

## Decide before porting

Write this estimate down and show it to the user before any GPU code:

```text
t_cpu      = max(bytes per step / bandwidth, FLOP / peak) on all cores, or the measured time
t_gpu      = max(bytes per step / GPU bandwidth, FLOP / GPU peak)
t_transfer = bytes copied per step / bus bandwidth
```

Port when `t_gpu + t_transfer` clearly beats `t_cpu` for the whole application (Amdahl: include what
stays on the CPU). A memory-bound loop that touches each byte once and gets its data from the host
every time never wins: the bus is slower than CPU memory. Example: 160 MB per frame at 25 GB/s is
6.4 ms for the copy alone, while eight cores read it from memory at 50 GB/s in 3.2 ms. Say so and
propose threads and SIMD, or move the producer of the data to the GPU as well. Many FLOP per byte
(n-body forces, option pricing) can still pay for the copy.

## Limits to compute first

| Limit | Formula | Note |
| --- | --- | --- |
| Peak | clock x compute units x FLOP per unit and cycle | use the double-precision rate: consumer cards run it at 1/32 or 1/64 of single precision |
| Memory | transfer rate per pin x bus width in bits / 8 | measure with BabelStream; expect less than theory |
| Bus, PCIe x16 | about 16 (3.0), 32 (4.0), 64 (5.0) GB/s per direction in theory | measure; pageable host memory is slower than pinned |
| Capacity | bytes of all arrays plus halos | leave room for the driver and buffers |

Look the card up in the vendor's data sheet or ask the tool (`nvidia-smi`, `rocminfo`, `clinfo`).
Never quote its numbers from memory.

## What suits a GPU

- Good: the same operation on 100 000 or more independent items, regular access, data that stays
  there.
- Poor: little parallelism, random access, long divergent branches (lanes of a warp run both sides),
  allocation inside the kernel, deep recursion, or small problems: a kernel launch costs
  microseconds.
- Several threads per lane hide memory latency, so a GPU needs far more parallel work than it has
  lanes. A 1024-cubed grid split along one dimension gives 1024 pieces: too few. Collapse two or
  three.

## Plan the decomposition

1. List the kernels with their share of the run time, bytes and FLOP, and mark reductions, scans and
   scatter writes: these need library calls or atomics, not a plain loop.
2. Decide which arrays live on the device for the whole run, and which halos or results come back.
3. Choose the layout: structure of arrays, with the fastest index run through by neighboring
   threads. That is the opposite of a CPU loop, where one thread runs along the contiguous index. A
   Kokkos `View` switches it for you.
4. Choose the model (table in `gpu-programming.md`) and keep a CPU path that gives the reference
   result.

## Data movement

- Allocate and initialize on the device, once, outside the time loop. Copy back only for output.
- The first working version is often slower than the CPU because every kernel copies its arrays. Fix
  that before tuning kernels: in the book's triad it is the step from 119 ms to 0.6 ms.
- Pin host buffers that are copied often (`cudaMallocHost`, `omp_alloc` with a pinned trait), not
  all memory: pinned pages are taken from the system.
- Overlap copy, compute and copy back with separate streams or queues when the data arrives in
  pieces.
- Managed or unified memory is fine to get started. Page migration then hides in the kernel time:
  profile it.
- Integrated GPUs share the CPU's memory and bandwidth: no bus copy, but memory-bound loops gain
  little.

## Several GPUs and MPI

- Default: one rank per GPU. Choose it by the node-local rank (`MPI_Comm_split_type` with
  `MPI_COMM_TYPE_SHARED`), and check the binding, because some launchers already show each rank one
  device.
- Give MPI device pointers only if the library is built for it: check with
  `MPIX_Query_cuda_support()` (Open MPI) or the site's documentation. A library without it usually
  crashes.
- Finish the kernel that packs the halo (synchronize the stream) before `MPI_Isend`: MPI does not
  know about streams.
- Compute the interior while the halo travels. Pack strided halos on the device into a buffer.

## Order of a port

1. CPU version with tests, tolerance and an all-core baseline time.
2. One kernel at a time to the device, with copies around it. Compare results after each one.
3. Widen the data region until nothing is copied inside the time loop. Prove it with a transfer
   count.
4. Only then tune: collapse, block size, layout, fused kernels.
5. Report kernel time, transfer time and total separately.

If no GPU is available, say that the device code is untested. Compiling is not testing, and a
fallback run on the host is not a GPU run.

## Profiling

- Timeline first: `nsys profile -o run ./app`, then `nsys stats run.nsys-rep`. Look for copies
  between kernels, gaps, and many tiny kernels.
- One kernel next: `ncu -o kernel ./app` (`-k <name>` selects one). Memory throughput near the limit
  means memory bound: reduce bytes. Low occupancy means too little parallel work or too many
  registers.
- OpenACC with the NVIDIA compiler: `NVCOMPILER_ACC_NOTIFY=3` prints each kernel launch and copy.
- AMD: `rocprofv3` or ROCm Systems Profiler. Intel: VTune and `unitrace`. Check the installed
  version's help.
- A kernel call returns before the kernel ends. Without a synchronization before both timer
  readings, the time is that of the launch.
- Correctness: `compute-sanitizer --tool memcheck` and `--tool racecheck` (shared memory only).

## Energy and fair comparisons

- Upper bound: `energy = devices x TDP x hours`. A GPU draws more power, so it saves energy only
  when its speedup exceeds the power ratio. Count the host as well.
- Compare with all cores of a CPU of the same generation, vectorized, and include the transfers.
- Try containers or a cloud instance for hardware you lack; stop the instance afterwards, and never
  write credentials into the image.
