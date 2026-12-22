# Global sums: accuracy and reproducibility

## Contents

- [Two separate goals](#two-separate-goals)
- [Is it rounding or a bug?](#is-it-rounding-or-a-bug)
- [Methods on one core](#methods-on-one-core)
- [Compiler flags](#compiler-flags)
- [Threads](#threads)
- [MPI](#mpi)
- [GPUs and libraries](#gpus-and-libraries)
- [Mistakes in the book's code](#mistakes-in-the-books-code)

## Two separate goals

Floating-point addition is commutative but not associative. Threads, SIMD lanes and ranks change
the grouping, so the last digits change. Ask which of these is needed, because the solutions
differ:

- **Accurate**: the error is near one rounding whatever the order. Compensated sums do this.
  Results of different runs then usually agree in all printed digits, but not by guarantee.
- **Bitwise reproducible**: identical bits for any thread or rank count. This needs a fixed order
  (fixed blocks) or an order-independent accumulator (binned or exact). It does not have to be
  more accurate.

If neither is needed, use a plain reduction and compare with a tolerance. Do not gather, sort and
add serially: it costs O(N log N) work and all the data on one rank.

Subtracting nearly equal values (catastrophic cancellation) destroys digits that were already
rounded. A better sum helps only if the terms themselves are accurate.

## Is it rounding or a bug?

"It is only rounding" often hides a real bug such as stale ghost cells or cells counted twice.
Switch to a compensated sum: rounding differences shrink to about `1e-16` relative, a bug stays.
Worst-case error of a plain sum of `n` terms is about `n x 1.1e-16 x sum|x| / |sum x|`; a
difference above that is not rounding.

## Methods on one core

Sum of 2^24 doubles, half `1e-1` and half `1e-10`, on a desktop x86 CPU with `gcc -O3`
(`examples/global-sum/`). Measure on the target machine; the ratios depend on the CPU and on
whether the data fits in cache.

| Method | Relative error | Time | Notes |
| --- | --- | --- | --- |
| plain loop | 2e-11 | 8 ms | strict FP: not vectorized |
| `long double` | 6e-14 | 12 ms | 80 bits on x86 Linux only, see below |
| pairwise | 2e-15 | 6 ms | recursive, plain loop on 128 elements at the leaves |
| Kahan | 6e-17 | 30 ms | fails if a term exceeds the running sum |
| Neumaier | 6e-17 | 13 ms | handles any order of magnitudes, has a branch |
| two-sum, 8 lanes | 6e-17 | 8 ms | no branch, vectorizes, same cost as the plain loop here |

- **Default choice: two-sum with a separate error accumulator, in independent lanes.** A strict
  compiler cannot vectorize a single Kahan loop, because each step depends on the previous one.
  Keep one sum and one correction per lane in small arrays and merge them with two-sum.
- Kahan on `1 + 1e100 + 1 - 1e100` returns 0; Neumaier and two-sum return 2.
- A compensated sum works as if in twice the precision and then rounds. With extreme
  cancellation (`sum|x| / |sum x|` near `1e16`) digits are still lost; use an exact accumulator.
- `long double` is 80 bits on x86 Linux and macOS, 128-bit software (slow) on AArch64 Linux, and
  the same as `double` on Apple silicon and with MSVC. Do not build portable accuracy on it.
- `__float128` is a software type, many times slower than two-sum.

## Compiler flags

`-ffast-math` and `-Ofast` allow the compiler to simplify `(t - s) - y` to 0. The code still
compiles, runs at full speed, and returns the plain sum. Checked with gcc: the Kahan error goes
from `6e-17` to `1e-10`.

- Build the file with `-O3`. To make mistakes visible, stop the build:
  `#if defined(__FAST_MATH__) || defined(__ASSOCIATIVE_MATH__)` then `#error`. clang and gcc 11
  define neither macro for `-funsafe-math-optimizations` or `-fassociative-math`. In clang add
  `#pragma clang fp reassociate(off)`, before `#include <immintrin.h>` if intrinsics are used
  (checked with clang 21). Reject a nonzero `__FINITE_MATH_ONLY__` too if you call `isfinite`.
- Intel `icx` and `icpx` default to `-fp-model=fast`; add `-fp-model=precise` (untested here).
- If other files need fast math, compile the summation file separately.
- An infinite term or an overflow makes the correction NaN. Fall back to the plain sum when the
  result is not finite, or blow-up checks with `isinf` stop working.

## Threads

- `reduction(+: s)`: fast; bits change with the thread count, and OpenMP does not fix the order
  in which the private copies are combined.
- **Bitwise identical for any thread count**: cut the data into blocks of fixed size (for example
  4096 elements), store one partial sum per block, add the partial sums serially in block order.
  The blocks must not depend on the number of threads. Cost: one small array.
- A Kahan loop inside `omp parallel` with `reduction(+: sum)` for the per-thread results throws
  the corrections away when the threads are combined. Combine (sum, correction) pairs.
- C++ `std::reduce` may regroup, so its result for floating point is unspecified in the last
  digits; `std::accumulate` is ordered and serial. oneTBB has `parallel_deterministic_reduce`.

## MPI

- The standard only recommends that `MPI_Reduce` return the same result for the same arguments in
  the same order. A different rank count or placement gives no promise.
- A compensated local loop followed by `MPI_SUM` keeps only the rounded local sums. Send
  (sum, correction) pairs with a contiguous type of 2 doubles and an `MPI_Op_create` operation.
  That is accurate, but not guaranteed bitwise identical, because adding pairs also rounds. On
  easy data the bits agree anyway; on nearly cancelling data they change from 1 to 2 ranks.
  Test a reproducibility claim on such data, or the test cannot fail.
- Bitwise identical for any rank count: fixed global blocks. Cut the global index range into a
  fixed number of blocks, give each rank whole blocks, gather the block sums and add them in block
  order. Works when the global order of cells is fixed; it does not work if the decomposition
  splits blocks or the mesh is renumbered.
- Any decomposition: ReproBLAS (binned sums with MPI operations) or an exact accumulator
  (fixed-point or "superaccumulator", for example ExBLAS). For a bounded range, scaled 64-bit or
  128-bit integers are the simplest exact accumulator. Get the largest magnitude with `MPI_MAX`,
  choose a power-of-two scale that leaves `log2(n) + 1` spare bits, and reject NaN and infinity
  first (converting them to an integer is undefined). Terms too small for the scale are truncated,
  the same way for every rank count.

Tested example: `examples/global-sum/` (all methods above, OpenMP and MPI, bits compared across
thread and rank counts).

## GPUs and libraries

CUB (part of CCCL) takes the guarantee as an argument from CCCL 3.1 on. `DeviceReduce` defaults to
`run_to_run`:

```cpp
#include <cub/device/device_reduce.cuh>
#include <cuda/execution>

auto env = cuda::execution::require(cuda::execution::determinism::gpu_to_gpu);
cudaError_t err = cub::DeviceReduce::Sum(in, out, n, env);   /* n is int here */
```

Tested with CCCL 3.6.1 and CUDA 12.4 on one desktop GPU, 2^27 doubles:

| Level | Promise | Time | Same bits after shuffling the input |
| --- | --- | --- | --- |
| `not_guaranteed` | none | 3.4 ms | no |
| `run_to_run` | same GPU, same input | 4.0 ms | no |
| `gpu_to_gpu` | any GPU | 12.6 ms | yes (binned accumulator) |

- NVIDIA quotes 20 to 30 % extra time for `gpu_to_gpu` on a data center GPU; here it was 3x.
  Measure it. The guarantee holds for a fixed CCCL and CUDA version only.
- Not every type and operator is supported; an unsupported request fails to compile.
- Bits that match between GPUs do not automatically match a CPU sum of the same data.

## Mistakes in the book's code

Do not copy these; the companion code and course material repeat them.

- The pairwise sum (listing 5.17) is right only when `n` is a power of two; for 7 ones it returns
  4. It also needs a scratch array. Use the recursive form.
- The Kahan listing adds the correction from the previous step, which delays each term by one
  iteration. It works, but is slightly less accurate than the standard form when signs are mixed.
- An error of exactly 0.0 in its result table means "equal to the reference after rounding". The
  reference is itself a rounded double, which is why quad precision looks worse there.
