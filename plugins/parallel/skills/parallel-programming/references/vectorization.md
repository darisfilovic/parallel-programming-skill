# Vectorization (SIMD)

## Contents

- [Order of work](#order-of-work)
- [Is it vectorized? Check the machine code](#is-it-vectorized-check-the-machine-code)
- [Why a loop stays scalar](#why-a-loop-stays-scalar)
- [omp simd is a promise](#omp-simd-is-a-promise)
- [Conditions, sqrt and minimum](#conditions-sqrt-and-minimum)
- [Flags](#flags)
- [One binary for several CPUs](#one-binary-for-several-cpus)
- [Function calls](#function-calls)
- [Intrinsics and vector types](#intrinsics-and-vector-types)
- [What the book has wrong or outdated](#what-the-book-has-wrong-or-outdated)

Statements marked "checked" were compiled on x86-64 with gcc 11, 13 and 16 and clang 21, unless a
version is named. Not tested here: running AVX-512 code, Arm, Intel, Cray and MSVC compilers.

## Order of work

1. Is the loop memory bound? Then wider vectors change little; cut the bytes first
   (`performance-limits.md`). A triad from main memory gains almost nothing.
2. Use a tuned library if one exists (BLAS, LAPACK, FFT).
3. Let the compiler do it: unit stride, structure of arrays, `restrict`, variables declared inside
   the loop, no calls it cannot inline, no early exit.
4. Add `#pragma omp simd` with the right clauses where the compiler is too careful.
5. Use vector types or intrinsics only for a hot loop that still fails. Do not write assembler.

Measure against a build with vectorization off (see [Flags](#flags)). Divisions and square roots
gain less than the lane count, because the wide divider is slower: 1.6x to 1.8x with 4 lanes in
`examples/simd-loops/`.

## Is it vectorized? Check the machine code

A report that says "vectorized" is not proof. For the time step loop below gcc prints
`loop vectorized using 32 byte vectors` while every square root and division still runs scalar
(checked, all three gcc versions). Look at the instructions:

```sh
objdump -d --no-show-raw-insn kernels.o | grep -E '\bv?(sqrt|div|add|mul|fmadd[0-9]+)p[ds]\b'
```

- These are x86 names (without `v` in SSE code). `pd`/`ps` is packed, `sd`/`ss` is scalar. The
  register alone proves little: scalar code uses `xmm` too, and `ymm`/`zmm` may only hold a mask
  or a blend.
- likwid: compare `FP_ARITH_INST_RETIRED_SCALAR_DOUBLE` with the 128B, 256B and 512B packed counts
  together. One of them at 0 only means that another width was used.
- `make report` in `examples/simd-loops/` prints the report next to the instruction count.

## Why a loop stays scalar

| Cause | Fix |
| --- | --- |
| gcc `-O2`, trip count unknown | see below |
| pointers may alias | `restrict`, or `omp simd`; otherwise a run-time check and two versions |
| floating-point `+` reduction | `omp simd reduction(+ : s)`; `-O3` alone keeps the order |
| `sqrt`, `/` under an `if` | `-fno-math-errno -fno-trapping-math` (gcc needs both) |
| min or max on doubles, clang | separate the minimum, see below |
| call to a function in another file | inline it |
| real dependence | `safelen`, blocks, or another algorithm |
| strides, AoS, indirect index | change the layout; gathers rarely pay |

**gcc `-O2`:** since version 12 it vectorizes, but with the `very-cheap` cost model, which allows no
run-time checks. `for (i = 0; i < n; i++) a[i] = b[i] + 1;` with `restrict` pointers stays scalar in
gcc 13 for every type. gcc 16 vectorizes it for `int` and `float`, and for `double` only with AVX2,
not with the default SSE2. Use `-O3`, `-O2 -fvect-cost-model=dynamic`, or `omp simd` with
`-fopenmp-simd` on the loops that matter (checked; gcc 11 also needs `-ftree-vectorize`). clang
vectorizes the loop at `-O2`.

## omp simd is a promise

The pragma tells the compiler that iterations may run together. Nothing is checked and nothing is
reported when that is false; whether the numbers are wrong depends on the compiler and the vector
width. Decide by the direction of the dependence:

| Loop body | Dependence | Correct form |
| --- | --- | --- |
| `s += x[i]` | reduction | `reduction(+ : s)` |
| `a[i] = f(a[i - 4])` | read after write, distance 4 | `safelen(4)` |
| `a[i] = f(a[i - lag])` | distance known at run time | blocks of `lag` iterations, `simd` inside |
| `a[i] = f(a[i + 1])` | write after read | legal as it is, no second array needed |
| `h[bin[i]] += w` | two lanes, same bin | one histogram per lane, or compute the bins with `simd` and update in a scalar loop |
| scratch variable set outside | false dependence | declare it inside the loop, or `private` |

- A wrong pragma can stay hidden for years. gcc 11 and 13 keep the histogram scalar and correct;
  gcc 16 and clang 21 vectorize it and lose counts. Test the vector build against a scalar one.
- Avoid `#pragma omp ordered simd`. It is correct OpenMP, but clang 14 and 16 to 20 ignored it in
  our tests and lost counts without a warning. clang 21 is right, because it no longer vectorizes
  such a loop ([LLVM issue 95611](https://github.com/llvm/llvm-project/issues/95611)).
- `simdlen(n)` is only a preference; `safelen(n)` is the correctness limit.
- `aligned(p : 64)` is a promise too: a wrong one crashes. Without a number the value is
  implementation defined, not 64. Unaligned loads of aligned data cost nothing on current CPUs,
  so leave the clause out unless a measurement says otherwise.
- The pragma does nothing without `-fopenmp-simd` or `-fopenmp`. gcc `-Wall` then warns; clang is
  silent unless `-Wsource-uses-openmp` is on.
- `omp parallel for simd` gives threads and vectors.

Tested example: `examples/simd-dependence/`.

## Conditions, sqrt and minimum

```c
#pragma omp simd reduction(min : mindt)
for (int i = 0; i < n; i++)
    if (type[i] == REAL_CELL) {
        double dt = sigma / ((fabs(u[i]) + sqrt(g * h[i])) / dx[i]);
        if (dt < mindt) mindt = dt;
    }
```

A vector version computes all lanes and masks the unwanted ones. That may set `errno` or
floating-point flags for skipped cells.

- **gcc** needs `-fno-math-errno` and `-fno-trapping-math` together. One of them changes nothing
  (checked). Rewriting the `if` as `?:` does not replace the flags.
- **clang** rejects the loop: "value that could not be identified as reduction". It wants
  `-ffinite-math-only -fno-signed-zeros`. The first lets the compiler delete `isnan` checks.
- **Works in both, without giving up NaN:** compute a block of `dt` values into a small array in an
  `omp simd` loop, with a large value for skipped cells, then take the minimum in a second loop.
  Flags: `-fno-math-errno -fno-trapping-math`. Neither assumes that NaN is absent.
- All arrays are now read for every `i`, also for skipped cells: they must be valid there.
- `dt < mindt` is false for NaN, so a broken cell is skipped silently, in scalar code too. If the
  run should stop, test for it separately.

Do not reach for `-ffast-math`: it also reorders sums and deletes compensation (`global-sums.md`).

Tested example: `examples/simd-loops/`.

## Flags

| | gcc | clang |
| --- | --- | --- |
| Vectorize | `-O3` | `-O2` |
| Report | `-fopt-info-vec-optimized`, `-fopt-info-vec-missed` | `-Rpass=loop-vectorize`, `-Rpass-missed=...`, `-Rpass-analysis=...` |
| `omp simd` only | `-fopenmp-simd` | `-fopenmp-simd` |
| Off, whole file | `-fno-tree-vectorize` | `-fno-vectorize -fno-slp-vectorize` |
| Off, one loop | `#pragma GCC novector` (gcc 14 or newer) | `#pragma clang loop vectorize(disable)` |

gfortran takes the gcc flags; the directive is `!$omp simd`.

From the vendor documentation, untested here:

- Intel `icx`/`ifx`: `-xHost` or `-xCORE-AVX512`, `-qopt-report=3`, `-qopenmp-simd`. `-O2` and
  `-O3` alone do not turn on Intel's own loop optimizations. `#pragma simd` is gone; use `omp simd`.
- Cray `craycc` is based on clang; loop report with `-fsave-loopmark`. `crayftn` keeps `-h` flags.
- MSVC: `/arch:AVX2`, `/Qvec-report:2`, `#pragma loop(no_vector)`; `omp simd` needs
  `/openmp:experimental`.

**Instruction set.** Without a flag, x86-64 compilers generate SSE2: 2 doubles and no FMA.
`-march=x86-64-v3` is AVX2 with FMA, `-march=x86-64-v4` is AVX-512. `-march=native` fits only the
build machine and dies with "Illegal instruction" on an older CPU. `-mavx2` does not include FMA.

**512 bits.** Building for an AVX-512 CPU does not mean `zmm` registers (checked, machine code):

| `-march` | gcc 16 | clang 21 |
| --- | --- | --- |
| `skylake-avx512`, `icelake-server`, `sapphirerapids`, `graniterapids` | 256 | 256 |
| `x86-64-v4` | 512 | 256 |
| `znver4`, `znver5` | 512 | 512 |

`-mprefer-vector-width=512` changes it. Measure both: 512-bit code can lower the clock on older
Intel servers.

## One binary for several CPUs

- `__attribute__((target_clones("default", "arch=x86-64-v3", "arch=x86-64-v4")))` compiles a
  function several times and picks one at program start. gcc 13 and 16 and clang accept these
  levels, gcc 11 does not ("no dispatcher found"), and ELF ifunc support (Linux with glibc).
- `"avx2"` as a clone target has no FMA. Use the `arch=` levels.
- Only the marked function is cloned. A function it calls and does not inline stays at the baseline,
  scalar and without FMA.
- Clones use generic tuning, so an `x86-64-v4` clone may use 512 bits where `-march=native` uses 256.
- By hand: `__attribute__((target("avx2")))` on each version and `__builtin_cpu_supports("avx2")`
  for the choice. See `examples/simd-kahan/`. Do not compile a whole C++ file with `-mavx2` if it
  uses inline functions or templates from shared headers: the linker may keep the AVX2 copy for
  every caller.
- Arm SVE code is vector length agnostic: one binary runs on 128 to 2048 bits. Do not fix
  `-msve-vector-bits` in a portable build.

## Function calls

- Best: `static inline` in a header, so the body is visible and inlined.
- `#pragma omp declare simd` on declaration and definition makes gcc build vector versions
  (`_ZGVdN4vv_flux`). **clang 21 ignores it on x86-64**: no vector version and a scalar call.
- `sin`, `exp`, `pow`: gcc calls glibc's vector versions with `-ffast-math` (confine it to that
  file); clang does with `-fno-math-errno -fveclib=libmvec`. Their error is a few units in the last
  place, larger than the scalar functions.

## Intrinsics and vector types

Compensated sums need a build that rejects fast-math flags. In clang put
`#pragma clang fp reassociate(off)` before `#include <immintrin.h>`: after it, the pragma does not
cover the intrinsics, and `-funsafe-math-optimizations` deletes the correction (checked).

Check each of these in every review:

1. `for (i = 0; i < n; i += 4)` reads and writes past the end unless `n` is a multiple of 4. Use
   `i + 4 <= n` and a scalar loop, or a masked load (`_mm512_maskz_loadu_pd`).
2. `_mm256_load_pd` and `*(v4d *)&x[i]` need 32-byte alignment. Use `_mm256_loadu_pd` or `memcpy`.
3. Results in a `static` buffer make the function unsafe for threads.
4. Combine the lanes as carefully as the loop: a compensated sum must keep the lane corrections and
   add lanes and remainder with compensation.
5. Every version needs the same tests: `n` from 0 to a few vector lengths, all offsets.

Choices, from portable to specific: `omp simd` over small lane arrays; gcc and clang vector
extensions (`vector_size(32)`, any architecture); C++ libraries (Agner Fog's vector class, xsimd,
Highway); C++26 `std::simd`, experimental in libstdc++ since GCC 16; intrinsics.

Compensated sum of 2^20 doubles in cache: plain loop 0.46 ms, scalar two-sum 0.94 ms, AVX2 two-sum
0.24 ms with an error near rounding (`examples/simd-kahan/`).

## What the book has wrong or outdated

- `#pragma omp collapse(2)` is not a directive: gcc ignores it, clang reports an error. Write
  `omp simd collapse(2)` or `omp for collapse(2)`.
- `aligned` does not mean 64 bytes, and `aligned_malloc` is not a standard function: use
  `aligned_alloc` (the size should be a multiple of the alignment) or `posix_memalign`.
- Two of the three vector Kahan listings have no remainder loop, and all three delay each term by
  one step and return through a static array.
- `-fstrict-aliasing` is on at `-O2`; it concerns types and does not say that two `double *` differ.
  Only `restrict` says that.
- Intel `icc` was removed in oneAPI 2024.0; its flags `-ansi-alias`, `-vecabi` and the
  `#pragma simd` examples are for that compiler.
