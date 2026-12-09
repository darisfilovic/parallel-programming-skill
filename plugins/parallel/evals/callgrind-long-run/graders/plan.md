---
type: llm
weight: 3
---

PASS only if the answer recommends both:

- a representative but much smaller run for Callgrind: a smaller input, fewer time steps or
  iterations, or limiting collection to the region of interest (for example
  `--instr-atstart=no` with `CALLGRIND_START_INSTRUMENTATION` / `CALLGRIND_STOP_INSTRUMENTATION`,
  `--toggle-collect`, or `callgrind_control`);
- a sampling profiler with low overhead for the real, full-size threaded run, such as
  `perf record -g` with `perf report`, Intel VTune, AMD uProf or HPCToolkit.

It must also keep an optimized build for profiling and add debug symbols (for example
`-O2 -g` or `-O3 -g`, optionally `-fno-omit-frame-pointer`), rather than profiling a `-O0`
build. FAIL if it recommends profiling a `-O0` build to find the hot spots.
