---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- explains that `ru_maxrss` is reported in kilobytes (KiB) on Linux but in bytes on macOS, so
  both values are the same 16 GiB (17179869184 bytes = 16777216 KiB) and the program does not
  use more memory on the Mac;
- explains that `malloc` only reserves virtual address space and that physical pages are
  assigned on first touch, so the resident set size (RES in `top`) grows as the array is
  filled, not at the `malloc` call;
- names at least one reliable way to get the peak resident memory, for example `VmHWM` in
  `/proc/<pid>/status` (or `/proc/self/status`) on Linux, GNU `/usr/bin/time -v` ("Maximum
  resident set size") on Linux or `/usr/bin/time -l` on macOS, or a heap profiler such as
  Valgrind Massif or heaptrack.
