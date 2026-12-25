# Performance limits: bandwidth, roofline, machine balance

Use this to decide what limits a kernel (arithmetic or data movement) before optimizing it, and
to check whether a measured rate is plausible. Peak FLOP rate is in
`references/performance-models.md`.

## Contents

- Speeds and feeds
- Theoretical memory bandwidth
- Measuring bandwidth
- Arithmetic intensity
- The roofline model
- Machine balance and what to do in each region
- Temporal blocking
- GPUs
- Where the book is outdated

## Speeds and feeds

- A kernel is limited by how fast the hardware computes (FLOP/s, integer ops, instruction
  issue) or by how fast data arrives (bandwidth of each cache level, DRAM, network, disk).
  On current CPUs and GPUs most scientific loops are limited by DRAM bandwidth, not FLOPs.
- Bandwidth limits apply only when data streams: contiguous, predictable, every loaded byte
  used. Random or pointer-chasing access is limited by latency instead (on the order of a
  hundred nanoseconds to DRAM), which is far worse.
- Strided access wastes cache lines. With 64-byte lines and 8-byte doubles, using one value
  per line gives at most 1/8 of the streaming bandwidth. Estimate
  `effective bandwidth = fraction of each cache line used x measured bandwidth`.
- Index arithmetic in multidimensional arrays and instruction-cache misses can also limit a
  loop; check them before assuming FLOPs or bandwidth.

## Theoretical memory bandwidth

`peak bytes/s = transfer rate (MT/s) x bytes per transfer x channels x sockets`

- DDR4 and DDR5 channels are 64 bits wide: 8 bytes per transfer. A DDR5 DIMM splits its
  channel into two independent 32-bit subchannels; together they are still one 64-bit
  channel, so do not count them twice. ECC bits carry no data.
- Example: DDR5-5600, 4 channels, 1 socket: `5600e6 x 8 x 4 = 179.2 GB/s`.
- LPDDR and HBM parts quote the total bus width; use `MT/s x bus width in bytes`, or the
  vendor's bandwidth figure for unified-memory SoCs.
- MT/s x bytes gives decimal units (GB/s = 10^9 bytes/s). Do not relabel it as GiB/s.
- Populate every channel: one DIMM per channel on all channels. Missing DIMMs cut bandwidth
  proportionally.
- Peak is an upper bound. A measured value above it means the data sat in a cache.

## Measuring bandwidth

Run a triad (`a[i] = b[i] + s * c[i]`) or STREAM on all cores. Tested example:
`examples/triad-bandwidth/`.

- **Array size:** each array at least 4x the total last-level cache of the cores used, or the
  run measures cache bandwidth. STREAM 5.10's default (10 million doubles, 80 MB per array)
  is too small for CPUs with large L3 caches; set `-DSTREAM_ARRAY_SIZE`. Arrays above 2 GB
  in static storage may need `-mcmodel=medium`.
- **Threads:** one per physical core, pinned (`OMP_PROC_BIND=close` or `spread`,
  `OMP_PLACES=cores`). On hybrid CPUs (performance and efficiency cores) record which cores
  ran; the slower cores change the result.
- **First touch:** initialize the arrays in parallel with the same static schedule as the
  kernel, so pages land on the NUMA node that uses them. Serial initialization on a
  multi-socket node puts every page on one socket, which can halve the measured bandwidth.
- **Write-allocate:** STREAM counts 24 bytes per triad iteration and 16 per copy. A store
  that misses the cache first reads the line, so real traffic is 32 and 24 bytes unless the
  compiler emits non-temporal (streaming) stores. Say which count a number uses.
- **Repeat** and report the best and median of several runs, threads, binding, compiler and
  flags. STREAM prints decimal MB/s.
- **Publishing:** results from modified STREAM code or runs outside its run rules must be
  labelled ("based on a variant of STREAM"). Treat numbers from your own kernel as your own
  benchmark.
- The Empirical Roofline Toolkit (ERT, Berkeley Lab, Python 3 since 2020) measures each cache
  level and the FLOP ceiling automatically. Its sample configs link `-lmpi_cxx`; Open MPI 5
  removed the C++ bindings, so delete that flag (use `mpicc` or `mpicxx` as `ERT_CC`).
- Untested here: the STREAM build flags, the ERT configuration change and the
  `nersc-roofline` scripts follow their sources (STREAM 5.10 source, ERT repository, Open MPI
  5 documentation) but were not run for this skill. The triad and roofline examples were.

## Arithmetic intensity

`I = floating-point operations / bytes moved` (FLOP/byte; multiply by 8 for FLOP per double).

- Count an FMA as 2 flops. Divide and square root count as 1 flop but cost many cycles.
- Say which bytes: DRAM traffic (the usual roofline), or traffic at a given cache level
  (hierarchical or cache-aware roofline). The same loop has a different intensity at each
  level.
- Count the bytes the hardware moves, not the variables in the source: write-allocate adds a
  read per store miss, and reused data that stays in cache is not reloaded.
- Count bytes the same way in the intensity and in the bandwidth you multiply it by. A STREAM
  or triad rate counts 24 bytes per triad iteration, so pair it with 2/24; pairing 2/32 with
  that rate counts write-allocate twice and under-states the bound by a quarter.
- Tools disagree: some count whole cache lines, some only used data; some count the full
  vector width of masked instructions; some include integer ops. Compare intensities only
  from the same tool and method.
- Examples (double precision, DRAM bytes, no cache reuse across iterations):
  - triad `a = b + s*c`: 2 flops / 24 bytes = 0.083 (0.0625 with write-allocate);
  - sum `s += a[i]`: 1 / 8 = 0.125;
  - 7-point stencil `c0*u + c1*(sum of 6 neighbours)` with perfect cache reuse: 8 flops per
    read and write of one double, 8 / 16 = 0.5 (0.33 with write-allocate);
  - dense matrix multiply: grows with the block size, compute bound when blocked well.

## The roofline model

`attainable FLOP/s = min(peak FLOP/s, I x bandwidth)`

- On log-log axes (intensity on x, FLOP/s on y) the bandwidth limit is a sloped line and the
  peak a flat one. A kernel's point lies under the roof; its distance below shows the room
  left.
- Use measured bandwidth for what code can reach and theoretical bandwidth only as an upper
  bound. Add a roof per cache level for a hierarchical roofline.
- Draw lower ceilings when the code cannot use the full peak: no FMA (half the peak), no
  vectorization (divide by the lane count), one thread (divide by the core count).
- Tested calculator: `examples/roofline/` (peak, bandwidth, intensity, attainable rate).
  For plots, Berkeley Lab's ERT and NERSC's `nersc-roofline` matplotlib scripts work;
  Intel Advisor draws a cache-aware roofline from a run (see `references/profiling.md`).

## Machine balance and what to do in each region

`machine balance = peak FLOP/s / bandwidth` (FLOP/byte), the ridge point where the two roofs
meet. Typical CPU nodes have a balance of roughly 5 to 15 FLOP/byte against DRAM; most
scientific kernels have intensities well below 1.

- **I < balance, memory bound:** more FLOPs are free, fewer bytes are not. Fuse loops over the
  same arrays, block for cache (also over time steps, see below), use smaller types where
  accuracy allows (float instead of double halves the bytes), use structure-of-arrays for
  vector loads, avoid write-allocate with non-temporal stores, fix NUMA placement. Vectorizing
  or hand-writing FMAs does not help a loop already at the bandwidth roof.
- **I > balance, compute bound:** vectorize, use FMA, use all cores, avoid divides in inner
  loops, then consider a GPU.
- **Far below both roofs:** latency, poor parallel efficiency, load imbalance or
  non-streaming access; profile before tuning.

## Temporal blocking

An iterative stencil on a grid larger than the last-level cache streams the whole grid through
memory in every step. More threads stop helping after a few cores. Temporal blocking advances one
cache-sized tile by several steps before moving on, so the grid goes through memory once per
`depth` steps.

- **Use it** when the sweep runs at the bandwidth roof, there are many steps, and nothing needs
  the whole grid after each one. A residual, an output or a time step computed from the whole grid
  limits the depth to the interval between them.
- **Skip it** when the grid fits in cache, when the arithmetic is the limit, or when a few steps
  are all there is. Measure plain sweeps against the triad rate first.
- **Overlapped tiles** are the simplest correct form: copy a tile plus a border of `depth` cells
  into a private buffer, advance it while the valid region shrinks by the stencil radius per step,
  and write back only the tile. Tiles are independent, so threads need no further synchronization.
- **Cost:** the borders are computed twice. For a tile of `a x b` cells and radius 1 the extra
  work is about `depth x (1/a + 1/b)`: depth 16 on 128 x 512 tiles costs about 16 %.
- **Size:** both buffers, border included, should fit in the private cache of a core (L2), and no
  more than the thread's share of a shared one. Then try a few depths and tile sizes.
- **Two arrays at the same offset within a 4096-byte page** can stall loads that follow stores on
  x86 (4K aliasing). Shift one buffer by half a page.
- **MPI:** the same idea with a halo of `depth` rows, exchanged once per `depth` steps: fewer
  messages, the same bytes in rows, and corners are needed for a 2D split.
- Diamond or wedge tiling avoids the double work, but the tiles depend on each other. Consider it
  only after overlapped tiles have been measured.
- Keep the plain sweep as the reference: with the same row kernel and `-ffp-contract=off` the
  results are equal bit for bit.

Tested example: `examples/omp-temporal-blocking/` (`make test`, and `make bench` to choose depth
and tile size).

## GPUs

- The same model applies with HBM or GDDR bandwidth and the GPU's peak for the precision and
  unit used (FP64, FP32, tensor cores).
- NVIDIA Nsight Compute shows a roofline chart per kernel. AMD's ROCm Compute Profiler
  (`rocprof-compute`, called Omniperf before ROCm 6.3) measures roofs with
  `rocprof-compute profile -n NAME --roof-only -- ./app`. Intel Advisor has a GPU roofline.
  (Untested here: no GPU in CI.)

## Where the book is outdated

The book (2021) is right about the model; correct these details:

- Its peak formula multiplies by hyperthreads and by one FMA unit. Count physical cores and
  every FMA unit; the book's laptop example reaches the same number only because both
  factors are off by two.
- It labels `MT/s x bytes` as MiB/s and GiB/s. The product is decimal MB/s and GB/s.
- The likwid computation `DP MFLOP/s + 4 x AVX DP MFLOP/s` double counts: likwid's
  `DP [MFLOP/s]` already includes the AVX operations weighted by vector width. Use
  `DP [MFLOP/s]` alone.
- The ERT config links `-lmpi_cxx`, which Open MPI 5 no longer has.
- The `lstopo` picture does not need cairo built from source; distribution packages ship a
  graphical `lstopo`, and `lstopo-no-graphics` or `lstopo --of console` print text. netloc
  was removed from hwloc in 2.10.
