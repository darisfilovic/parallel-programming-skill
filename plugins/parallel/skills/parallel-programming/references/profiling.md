# Profiling: hot spots, counters, frequency, memory

Profile to decide where to spend effort, not to explain every cycle. Start with the cheapest
tool that answers the question, and pick the next tool from its answer.

## Contents

- Choosing a tool
- Hardware inventory
- Hot spots and call graphs with Callgrind
- Sampling with perf
- Hardware counters with likwid
- Intel Advisor, VTune and other vendors' tools
- Clock frequency
- Memory use
- Untested here

## Choosing a tool

| Question | Linux | macOS | Notes |
| --- | --- | --- | --- |
| Which functions take the time? | `perf record -g`, VTune, AMD uProf | Instruments (Time Profiler) | sampling, low overhead, real threads |
| Exact call graph, instruction counts | Callgrind + KCachegrind | not supported on Apple Silicon | slow, threads serialized |
| FLOP rate, bandwidth, intensity | likwid-perfctr, Intel Advisor, `perf stat` | Instruments counters | needs counter access |
| Clock frequency, energy | `perf stat`, turbostat, likwid | `powermetrics` (root) | measure during the run |
| Peak memory | `/proc/<pid>/status`, Massif, heaptrack | `/usr/bin/time -l` | see Memory use |
| MPI or large parallel runs | HPCToolkit, Linaro MAP, TAU, Score-P | | sample per rank |

- Profile an optimized build with debug info: `-O2 -g` (or the production flags plus `-g`),
  and `-fno-omit-frame-pointer` for reliable call stacks. A `-O0` profile shows where
  unoptimized code is slow, which is often not where the real build is.
- Use a representative input: the same algorithmic paths and cache behavior as production,
  but small enough for the tool's overhead.
- Inclusive time includes the routines a function calls; exclusive (self) time does not. Hot
  spots are high exclusive time; high inclusive time points to the call path.
- Inlined functions disappear into their caller, and GCC renames clones
  (`smooth.constprop.0`, `.isra`, `.part`). Read per-line annotation instead of only the
  function list.

## Hardware inventory

- `lstopo` (hwloc) shows packages, cores, hardware threads, caches, NUMA nodes and PCI devices.
  Text: `lstopo-no-graphics` or `lstopo --of console`. File: `lstopo topo.svg`. Distribution
  packages are enough; no source build of cairo is needed.
- `lscpu` gives the model, core and thread counts, cache sizes and the instruction-set flags
  (`avx2`, `avx512f`, `fma`). `lscpu -e` lists each logical CPU with its core and, on hybrid
  CPUs, its maximum frequency, which separates performance from efficiency cores.
- `lspci | grep -i -E 'vga|3d|display'` lists GPUs; `nvidia-smi` or `rocm-smi` gives details.
- macOS: `sysctl hw` and `system_profiler SPHardwareDataType`. Windows: `wmic` is removed from
  current Windows 11; use PowerShell `Get-CimInstance Win32_Processor`.
- Vendor specification pages give clocks, channels and vector width; marketing pages often
  do not.

## Hot spots and call graphs with Callgrind

Tested example: `examples/callgrind-hotspot/` (profile, then check that the stencil is first).

```sh
valgrind --tool=callgrind --callgrind-out-file=callgrind.out ./app small-input
callgrind_annotate callgrind.out | head -30     # functions sorted by instructions (Ir)
callgrind_annotate --auto=yes callgrind.out     # per-line costs in the source
kcachegrind callgrind.out                       # call graph GUI (qcachegrind without KDE)
```

- Callgrind simulates the CPU: expect tens of times slower than native (about 20x measured
  for a simple arithmetic loop, more for memory-heavy code). It counts instructions, not
  time: a cache-missing load costs the same as a register add unless you add
  `--cache-sim=yes`.
- Valgrind runs one thread at a time, so OpenMP and pthread programs are serialized. Profile
  threaded runs with a sampling profiler.
- For a long run, shrink the input or the number of steps, or collect only a region:
  start with `--instr-atstart=no` and wrap the region in `CALLGRIND_START_INSTRUMENTATION;` and
  `CALLGRIND_STOP_INSTRUMENTATION;` from `<valgrind/callgrind.h>`, or use
  `--toggle-collect=function_name`.
- `callgrind_control -d` writes a profile of a running process so far. Interrupting with
  Ctrl-C (SIGINT) or SIGTERM still writes the profile; SIGKILL leaves an empty output file.
- `--dump-instr=yes` adds instruction-level data for KCachegrind's assembly view.
- Callgrind and Valgrind do not run natively on macOS on Apple Silicon; use Instruments.

## Sampling with perf

```sh
perf stat -e task-clock,cycles,instructions ./app      # IPC and the effective GHz
perf record -g ./app        # or --call-graph dwarf when there are no frame pointers
perf report                 # hot functions; perf annotate for lines
```

- Overhead is a few percent at the default rate, threads run for real, and the full-size
  input works. This is the first tool for a long or parallel run.
- Access: `kernel.perf_event_paranoid` controls unprivileged use. 2 allows measuring your own
  processes in user space; some distributions (Debian) set 3, which blocks unprivileged perf.
  Lowering it (`sudo sysctl kernel.perf_event_paranoid=2`) needs root and the user's
  approval: it lets every local user observe performance events. It reverts at reboot unless
  written to `/etc/sysctl.d`; restore the old value with the same command when done.
  On clusters ask the admins instead.
- On hybrid Intel CPUs perf lists separate PMUs (`cpu_core`, `cpu_atom`) and events differ
  between core types; pin the run or read both.
- `gprof` (`-pg`) is legacy: it misses time in shared libraries and handles threads poorly.

## Hardware counters with likwid

likwid (Erlangen, Linux only; 5.4 or later) reads hardware counters per core with named
metric groups.

```sh
likwid-topology                              # cores, caches, NUMA as likwid numbers them
likwid-perfctr -C 0-15 -g MEM_DP ./app       # pins to cores 0-15 and measures group MEM_DP
likwid-perfctr -C 0-15 -g MEM_DP -m ./app    # only the marked regions (Marker API)
```

- `-C` takes the cores this machine has. Copying a range from another machine (the book's
  `0-87` was an 88-core node) fails or measures the wrong cores. Use the same count as
  `OMP_NUM_THREADS`.
- `DP [MFLOP/s]` already includes vector instructions weighted by their width (scalar x1,
  128-bit x2, 256-bit x4, 512-bit x8, FMA counted twice by the hardware event).
  `AVX DP [MFLOP/s]` is the packed 256-bit part of that same total, plus the 512-bit part on
  AVX-512 CPUs (checked in likwid's group files). Never add the two.
- Use the `Sum` column for rates and volumes of the whole run, the `Avg` or per-core columns
  for ratios (CPI, intensity, clock). A summed ratio is meaningless.
- Groups depend on the CPU: AMD Zen has no `MEM_DP` (its counter cannot separate single from
  double precision); use `FLOPS_DP` and `MEM` and divide. `likwid-perfctr -a` lists groups.
- Marker API: `#include <likwid-marker.h>` (likwid 5 and later), compile with
  `-DLIKWID_PERFMON`, link `-llikwid`, call `LIKWID_MARKER_INIT` once in serial code,
  `LIKWID_MARKER_START("name")` / `LIKWID_MARKER_STOP("name")` around the region,
  `LIKWID_MARKER_CLOSE` at the end, and run with `-m`. Without `-DLIKWID_PERFMON` the macros
  compile to nothing.
- Access: build or configure with `ACCESSMODE=perf_event` to use the kernel's perf interface
  (subject to `perf_event_paranoid`) instead of the root access daemon and `modprobe msr`.
  Thermal readings need the MSR mode.

## Intel Advisor, VTune and other vendors' tools

- Intel Advisor and VTune are free in the oneAPI toolkits (Parallel Studio is discontinued).
  Advisor's command is `advisor` (`advixe-cl` is the old name):
  `advisor --collect=roofline --project-dir=./adv -- ./app`, then open the project in
  `advisor-gui`. It draws a cache-aware roofline with each loop as a point. On AMD CPUs it
  runs without official support and shows only the DRAM roof.
- VTune: `vtune -collect hotspots -- ./app`; full hardware-event analysis needs an Intel CPU.
- AMD uProf for AMD CPUs; Apple Instruments (`xctrace` on the command line) on macOS; Linaro
  MAP (formerly Arm MAP, Allinea MAP) and HPCToolkit for MPI codes.
- Intel Software Development Emulator (SDE) counts executed instructions by type, including
  FLOPs, on any x86 CPU, at a large slowdown.
- GPUs: Nsight Systems (timeline) and Nsight Compute (per kernel, roofline) for NVIDIA,
  `rocprof-compute` for AMD, VTune and Advisor for Intel GPUs.

## Clock frequency

- Turbo and power limits change the clock all the time; the nominal frequency is rarely what
  runs. Measure while the code runs, not idle.
- `perf stat ./app` prints cycles per task-clock as GHz: the average clock while the program's
  threads ran.
- `turbostat` (root): `Bzy_MHz` is the average clock while busy, `Avg_MHz` includes idle time.
- `likwid-perfctr` reports `Clock [MHz]` per core in most groups.
- `watch -n 1 "grep MHz /proc/cpuinfo"` or `lscpu` show instantaneous snapshots only.
- Wide vector code (AVX-512 on many Intel server CPUs) and all-core load run at lower clocks
  than single-core turbo. Use the clock measured under your load for peak estimates.
- Energy: RAPL via `perf stat -e power/energy-pkg/` or `likwid-powermeter`; see
  `references/performance-models.md`. Intel Power Gadget is discontinued (no downloads since
  October 2023); Intel points to its Performance Counter Monitor (PCM).

## Memory use

Tested example: `examples/peak-memory/` (first touch, `ru_maxrss` units, VmRSS and VmHWM).

- `malloc` reserves address space; memory becomes resident when first written. RSS grows while
  arrays are filled, so a snapshot early in the run under-reports.
- Linux: `grep -E 'VmRSS|VmHWM' /proc/<pid>/status` (current and peak); in code read
  `/proc/self/status`. `top -d 1 -p <pid>` on Linux; `top -l 0 -s 1 -pid <pid>` on macOS (the
  book's `top -s 1 -p` mixes the two).
- `getrusage` `ru_maxrss` is KiB on Linux but bytes on macOS, despite older Apple man pages.
- `/usr/bin/time -v ./app` (GNU time, package `time`, often not installed) prints "Maximum
  resident set size" on Linux; macOS uses `/usr/bin/time -l`. The shell keyword `time` does
  not report memory.
- Heap over time: `valgrind --tool=massif ./app` then `ms_print massif.out.<pid>`, or
  heaptrack on Linux.
- MPI: measure per rank and reduce with `MPI_MAX`; replicated arrays show up on every rank
  (see `references/performance-models.md`).

## Untested here

perf, likwid, turbostat, Intel Advisor, VTune, AMD tools, Instruments, Massif and heaptrack
commands follow their current documentation but were not run for this skill: the test
system blocks unprivileged perf events and has neither likwid nor Intel tools installed, and
CI has no hardware counter access. Callgrind, callgrind_annotate, callgrind_control, lstopo
and the examples were run.
