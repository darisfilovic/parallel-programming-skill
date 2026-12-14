# Data layout: arrays, structures and caches

Use this when choosing or reviewing data structures for performance-critical C, C++ or Fortran
code. Layout decides how many bytes each loop moves and whether it can vectorize, and it is
expensive to change late, so decide it before writing the kernels. Byte-counting models that
compare layouts are in `references/performance-models.md`.

## Contents

- Design around the data
- Multidimensional arrays
- Structures: AoS, SoA, AoSoA
- Cache lines and the three Cs
- Stores, streaming stores and gathers
- Where the book is outdated

## Design around the data

- Ask which fields each hot loop reads and writes, and how often, before choosing a layout.
  The best layout serves the hot loops, not the object model.
- Operate on whole arrays in a loop instead of calling a method per element. A non-inlined
  call per element costs call overhead, blocks vectorization and scatters instruction fetches.
  Keep classes and abstractions at the outer levels; make the inner loops plain arrays.
- Allocate large arrays once, up front, and reuse them. Hidden reallocation (growing a
  `std::vector` element by element, temporaries in expressions) costs time and bandwidth.
- Replace pointer-linked lists and trees in hot paths with index-linked arrays stored
  contiguously (next-index arrays, CSR-style offsets), and reorder them periodically.

## Multidimensional arrays

- C and C++ are row major: the last index is contiguous and belongs in the inner loop. Fortran
  is column major: the first index is contiguous. A loop order that fights the layout strides
  through memory and can be many times slower (see `examples/cache-conflict/`).
- The C idiom of one `malloc` per row gives `1 + rows` scattered blocks. They cannot go to MPI,
  `fwrite`, a GPU copy or Fortran in one call. Use one contiguous block instead:
  - one allocation holding the row pointers and the data (`examples/malloc2d/`), indexed
    `x[j][i]`, with `x[0]` as the flat data pointer;
  - a pointer to a variable-length array: `double (*u)[nx] = malloc(sizeof(double[ny][nx]))`.
    It needs no row-pointer table. C23 makes these variably modified types mandatory (only
    VLAs on the stack stay optional); C++ does not have them. Never put problem-size arrays on
    the stack;
  - a flat array with a manual index `u[j * nx + i]`, the most portable form.
- Compute sizes and flat indices in `size_t` and check `rows * cols * sizeof(T)` for overflow:
  60000 x 60000 already overflows `int`. MPI counts are `int`; for more than `INT_MAX`
  elements use the MPI-4 large-count calls (`MPI_Send_c`) or a derived datatype.
- C++23 has `std::mdspan` (a non-owning multidimensional view): `std::mdspan m(v.data(), ny,
  nx); m[j, i]`. `layout_left` gives Fortran order, `layout_stride` arbitrary strides. It works
  with the libstdc++ of GCC 16 (tested here, also from clang); check the standard library's
  status page for older compilers. Kokkos `View` provides the same with a layout chosen per
  device.
- Passing a C block to Fortran: C `u[j][i]` with `i` fastest is Fortran `u(i, j)` (1-based)
  with the first index fastest, so declare `u(nx, ny)` and pass the pointer to the first
  element. No transpose is needed. Use `bind(c)` and `iso_c_binding` kinds.
- Fortran arrays are contiguous unless sliced. Passing a non-contiguous section (`x(1, :)`) to
  an explicit-shape or assumed-size dummy makes the compiler copy it in and out. gfortran
  reports these with `-Warray-temporaries` at compile time and `-fcheck=array-temps` at run
  time. Avoid such slices in hot calls, or declare the dummy assumed-shape (`y(:)`) so it
  can take strides.

## Structures: AoS, SoA, AoSoA

- **Array of structures (AoS)**: `struct p { double x, y, z, mass; } p[n]`. Each element's
  fields share cache lines. Good when a loop uses most fields of each element together.
- **Structure of arrays (SoA)**: `struct { double *x, *y, *z, *mass; }`. Each field is its own
  contiguous array. Good when loops use a few fields at a time; vectorizes with plain vector
  loads; on GPUs gives coalesced access.
- Count the bytes. A loop that reads 2 of 8 doubles from a 64-byte AoS element still moves the
  whole 64-byte line: 25 percent utilization. SoA moves only the 16 bytes it uses, so a
  memory-bound loop can get up to 4x faster. `examples/layout-aos-soa/` measured 4.3x.
- Check `sizeof` and padding: compilers pad structures to the alignment of their largest
  member (7 doubles + 1 `int` = 60 bytes becomes 64). Order members from largest to smallest
  and use `_Static_assert(sizeof(struct p) == 64, "...")` when the size matters.
- Split lookup keys from values (`int *key; int *value;`): a search then reads only keys.
- **AoSoA** (`struct { double x[V], y[V], z[V]; } blocks[n / V]`) keeps fields contiguous in
  blocks of a vector length V and keeps each element's fields close. With V = 1 it is AoS, with
  V = n it is SoA. Pad each block to whole cache lines and align the array to 64 bytes, or a
  64-byte field block straddles two lines. It is meant to approach the better of AoS and SoA,
  but measure: in `examples/layout-aos-soa/` V = 8 (aligned, padded) was only about 1.2 to
  1.35x faster than AoS where SoA was 4.3x, and even in L1 cache it ran about 3x slower than
  SoA, so the cost was the short 8-element inner loop, not memory. Longer blocks (V = 1024)
  came close to SoA. Prefer it when different kernels use all fields together, or when one
  code must serve CPU and GPU.
- A per-element method that writes one field (say `radius`) into a structure other threads
  read invalidates their cache lines (coherency traffic, see below). Keep outputs in separate
  arrays.

## Cache lines and the three Cs

- Data moves in cache lines, 64 bytes on current x86 and most Arm cores. Apple M-series
  macOS reports 128 (`sysctl -n hw.cachelinesize`). On Linux query
  `getconf LEVEL1_DCACHE_LINESIZE`; in C++17 `std::hardware_destructive_interference_size`
  (64 with GCC 16 and clang 21 on x86-64). Never hard-code the line size into correctness.
- A miss costs on the order of 100 to 400 cycles, time for hundreds of flops. Classify misses:
  - **compulsory**: first touch of the data; the floor for a cold cache. Bytes the kernel must
    move at least once give its best-case intensity on the roofline;
  - **capacity**: the working set does not fit, so lines are evicted and reloaded. Fix by
    blocking (tiling) loops so the reused data fits, or fusing loops;
  - **conflict**: lines that map to the same set evict each other although the cache has room.
    Sets = cache size / (line size x ways); addresses that differ by a multiple of
    `cache size / ways` (4 KiB for a 32 KiB 8-way L1) share a set. Power-of-two leading
    dimensions trigger it. Fix by traversing contiguously or padding the leading dimension by
    a cache line (for example 4096 + 8 doubles). `examples/cache-conflict/` measured about 10x
    from padding and 20x from interchanging the loops;
  - **coherency** (the fourth C): a line written by one core and held by others is
    invalidated in their caches. False sharing (different threads writing different variables
    in one line) causes it without any real sharing; pad per-thread data to the line size or
    use reductions.
- Spatial locality uses the rest of each loaded line; temporal locality reuses data while it
  is still cached. Contiguous inner loops give the first; blocking and fusion give the second.
- Flush caches between timed repetitions (write an array larger than the last-level cache) when
  measuring cold-cache behavior, or say that the numbers are warm-cache.

## Stores, streaming stores and gathers

- A normal store first reads the line into cache (write-allocate), then writes it back: a
  store-only array costs twice its size in traffic. Count it in models.
- Non-temporal (streaming) stores bypass the cache and skip the read. Do not rely on the
  OpenMP `nontemporal` clause: GCC 16 and clang 21 emitted no streaming stores for it in a
  triad test here (x86-64, `-O3`, with and without `-mavx2`). Intrinsics work:
  `_mm_stream_pd` / `_mm256_stream_pd` (the address must be 16 or 32-byte aligned), then
  `_mm_sfence()`. Check the assembly for `movnt`. Use them only for large arrays that are not
  read again soon.
- Strided or indexed vector loads compile to gathers (AVX2 and AVX-512 `vgather`), which are
  much slower than contiguous loads. On Intel Skylake through Rocket Lake, the microcode
  mitigation for the Downfall (Gather Data Sampling) vulnerability made gathers slower
  still; gather-heavy code lost up to about 40 percent in published tests. Prefer layouts
  that let the hot loop load contiguously.

## Where the book is outdated

- It says C++ native multidimensional arrays were proposed for C++23: `std::mdspan` is in
  C++23 and ships in current standard libraries.
- Its `malloc2D` computes `jmax*imax` in `int` (overflow above about 46341 x 46341) and does not
  check for allocation failure. Use `size_t` and check, as in `examples/malloc2d/`.
- It treats 64-byte cache lines as universal. Apple M-series macOS reports 128 bytes; query it.
- C pointer-to-VLA indexing, mandatory since C23, gives contiguous 2D indexing without a
  row-pointer table; the book does not mention it.
- Its AoSoA claim (close to the better of AoS and SoA) did not hold for a short-block
  reduction measured here, even with aligned, padded blocks; treat it as something to
  measure.
- Gather costs grew on many Intel CPUs after the 2023 Downfall microcode update.
