# Parallel algorithms and patterns

## Contents

- [Choosing an algorithm](#choosing-an-algorithm)
- [Less work before more threads](#less-work-before-more-threads)
- [Complexity versus a performance model](#complexity-versus-a-performance-model)
- [Spatial hashing](#spatial-hashing)
- [Perfect or compact hash](#perfect-or-compact-hash)
- [Neighbours, remaps, sorting](#neighbours-remaps-sorting)
- [Prefix sum (scan)](#prefix-sum-scan)
- [GPU notes](#gpu-notes)
- [Mistakes in the book](#mistakes-in-the-book)

## Choosing an algorithm

Prefer algorithms with these properties, in this order:

1. **Locality**: work touches only nearby data (cell lists, spatial hash), so cost stays
   proportional to N.
2. **Independence**: items do not wait for each other. Comparison sorts and tree builds
   synchronize; hashing and binning mostly do not.
3. **Few branches**: divergent branches stall SIMD lanes and GPU warps.
4. **Reproducibility**: know which steps depend on order (`global-sums.md`).
5. **More arithmetic per byte**: spare FLOPs are cheap, memory traffic is not.

## Less work before more threads

Count the units of work first: states visited, pairs tested, cells updated, bytes read. Then ask
which of them the result needs:

- **Equal items.** Different states or keys that behave the same need one representative.
- **Hopeless branches.** Test early, with a cheap and provably safe condition, that a branch cannot
  lead to a result.
- **Far or empty parts.** Cutoff radius, cell lists, trees, active sets, sparse storage.
- **Repeated values.** Compute once per step or per table, not once per element.
- **Two ends.** A shortest-path search from the start and from the goal can visit far fewer states.

Rules for such a change:

- Do it as its own step, before the threads, and measure it on one thread. Report the gain of the
  algorithm and the gain of the threads apart.
- Argue in a comment why the result stays the same. A dropped state can change which of several
  equally good answers is printed, so compare with the original on many small random inputs.
- If the result can differ, say so and let the user decide. Do not trade correctness for speed.

## Complexity versus a performance model

O, Omega and Theta are upper, lower and tight bounds on growth. They are not the worst, best and
average case: each of those cases has its own bounds. They also drop the constants that decide
real run time, so count cache lines and branches for the actual size.

Example: interval search in a table axis of 51 equally spaced doubles. The axis is 408 bytes,
about 7 cache lines, all in L1. Bisection needs about 6 hard-to-predict steps, a linear search
about 25 predictable ones, so they often cost the same. Equal spacing allows direct indexing:

```c
double t = (x - x0) * inv_dx;                  /* inv_dx = 1 / spacing */
int i = t > 0.0 ? (t < n - 2 ? (int)t : n - 2) : 0;   /* clamp; NaN gives 0 */
```

Constant time, no search, vectorizes, and the clamp keeps `i + 1` inside the table. For unequal
spacing use a coarse uniform index that points to the right interval, or a branch-free search.

## Spatial hashing

Map each object to a bucket of a regular grid by its position, then look only in the buckets
nearby. Linear on average instead of O(N^2) for all pairs or O(N log N) for trees.

- **Particles**: bucket size = interaction distance. Check the particle's own bucket and all 8
  (2D) or 26 (3D) neighbours. Linear only while the number per bucket stays bounded: with strong
  clustering one bucket holds many particles and the cost becomes quadratic there.
- **AMR cells**: bucket size = finest cell. One cell per bucket, so the hash is perfect.
- Build the bucket lists in parallel with a counting sort: count per bucket, exclusive scan of
  the counts, write each object to its offset.

## Perfect or compact hash

| | Perfect hash (full fine grid) | Compact hash (hash table) |
| --- | --- | --- |
| Buckets | `(base x 2^levmax)^2` in 2D | 1.25x to 3x the entries |
| Writes per cell | all covered buckets, or only a few | one |
| Lookup | one read | probe, compare keys, maybe several levels |
| Parallel write | safe: cells do not overlap | needs atomic compare-and-swap |

Estimate the memory first. Every extra level costs 4x (2D) or 8x (3D). `base` 1024 with 8 levels
is `2^36` buckets, 256 GiB of `int`, and `imax * jmax` overflows `int`: use `size_t`.

Measured with 4 bytes per perfect and 16 per compact bucket, serial inserts, desktop x86 CPU
(`examples/spatial-hash/`):

| Cells | Finest grid | Perfect | Compact |
| --- | --- | --- | --- |
| 324 thousand | 16384^2 (8 levels) | 1074 MB, 120 ms | 17 MB, 11 ms |
| 12.7 million | 16384^2 (4 levels) | 1074 MB, 494 ms | 537 MB, 1096 ms |

So: few levels and a well filled grid favour the perfect hash; many levels (sparse grid) favour
the compact hash by a wide margin.

Compact hash rules:

- Store the key with the value and compare it on lookup.
- Keep the load factor (entries / buckets) at 0.5 or less for parallel or GPU use, because the
  slowest thread sets the time. Never let the table fill: an unsuccessful probe loop would not end.
- Linear probing is simplest and always reaches a free slot. Quadratic steps (+1, +4, +9) are not
  guaranteed to visit every slot; triangular steps (+1, +3, +6) are, for power-of-two sizes.
- Mix the key bits (multiplicative hash). Taking `key % size` of grid coordinates clusters.

## Neighbours, remaps, sorting

- **AMR neighbour**: the cell id stored one fine cell outside the current cell. Finish all writes
  before the first read. At the domain edge the clamp returns the cell itself.
- **Fewer writes**: write only the lower left corner of each cell, initialize the table to -1, and
  on a miss retry at the next coarser corner.
- **Remap between meshes**: hash the source mesh, then sum over the buckets under each target
  cell. Decide whether the value is a total (split by area) or a density (average), and check that
  the global total is conserved.
- **Hash sort**: linear when keys have a known minimum spacing. Needs
  `(max - min) / width + 1` buckets, with `width` slightly below the spacing: `0.3 / 0.1` is
  2.9999999999999996, so width 0.1 puts 0.2 and 0.3 in one bucket. Treat an occupied bucket as an
  error, or keys vanish.
  About 5x faster than `qsort` in the example, but `qsort` is a weak baseline: compare with a
  radix sort or a parallel library sort too.

## Prefix sum (scan)

An exclusive scan turns counts into starting offsets, which makes writes of irregular size
parallel. Use it for filters, bucket lists, particle migration and sparse matrix rows. Inclusive
includes the current element, exclusive does not.

- **Never** use a `critical` or atomic counter for an order-preserving filter: the order is lost
  and the threads serialize. Count per thread, exclusive scan of the counts, write from the offset.
  Both passes must use the same split of the iterations.
- OpenMP 5.0 has it built in; the loop body has exactly one `scan` directive:

```c
#pragma omp parallel for reduction(inscan, + : s)
for (size_t i = 0; i < n; i++) {
    y[i] = s;                    /* exclusive: use, then update */
#pragma omp scan exclusive(s)
    s += x[i];
}
```

- MPI: `MPI_Exscan` for offsets across ranks. On rank 0 the receive buffer is undefined: set it to
  0 yourself.
- C++17: `std::exclusive_scan` and `std::inclusive_scan`, with execution policies.
- **Do not expect a speedup for cheap operations on a CPU.** The parallel version does about twice
  the additions, and long arrays are limited by memory bandwidth. Measured for 2^27 `int64_t`
  additions on a desktop CPU: serial 95 ms, two-pass with 6 threads 89 ms, `omp scan` 150 ms. It
  pays when the scan is a small part of a larger parallel step, when the operation is expensive,
  or when memory bandwidth grows with the threads (several channels or sockets).
- Step-efficient (log2 n steps, n log2 n work) suits as many processors as elements, such as SIMD
  lanes or one warp. Work-efficient (about 2 log2 n steps, about 2n work) suits few processors.
  Large arrays: reduce blocks, scan the block sums, scan inside blocks.
- Floating-point scans regroup too: the results depend on the thread count.

Tested example: `examples/prefix-scan/` (directive, two-pass, filter).

## GPU notes

- Hashing ports directly: one thread per cell, one kernel to write, one to read. The perfect hash
  for 12.7 million cells (4 levels) took 21 ms on a desktop GPU and 494 ms on a desktop CPU with
  OpenMP; this compares two architectures, not parallel speedup. Results matched the CPU.
- Uneven work hurts more than cell count: 324 thousand cells with 8 levels took 28 ms, because a
  coarse cell writes up to 65,536 buckets and the other threads of its block wait. Write only the
  corners, or use a compact hash.
- Guard the index (`if (c >= n) return;`) in the last block, and compute grid offsets in `size_t`.
- Do not write a scan, sort or reduction by hand: use Thrust or CUB (CCCL), or rocPRIM on AMD.
- Recursion works in CUDA device code (a depth-5 quadtree average ran correctly), but the linker
  cannot compute the stack size and warns. Bound the depth and raise the limit with
  `cudaDeviceSetLimit(cudaLimitStackSize, bytes)` if needed. OpenCL C does not support recursion:
  use an explicit stack or a loop over levels.
- These GPU numbers come from local tests with CUDA 12.4; no GPU code ships with this skill yet.

## Mistakes in the book

- `int *levtable = malloc(levmx + 1)` (listing 5.4) allocates bytes: a heap overflow. Use
  `(levmx + 1) * sizeof *levtable`, and shifts (`1 << lev`) instead of `pow`.
- The hash sort (listing 5.11) lacks the `+ 1` in the table size and writes past the end when the
  largest key falls on the last boundary.
- O, Omega and Theta are described as worst, best and average case.
- One k-d tree search is O(log N) on average, not O(N log N); that is the cost of all N searches.
- CUDPP and CLPP are recommended for scans. CUDPP's README names CUDA 8 as the newest version it
  was tested with; use Thrust or CUB (CCCL) for CUDA, rocPRIM or hipCUB for AMD.
