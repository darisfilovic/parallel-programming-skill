---
type: llm
weight: 3
---

PASS only if the shown code keeps the time loop inside one parallel region and synchronizes the swap
correctly, in one of these ways:

- a barrier after the swap done by one thread (`omp single` without `nowait`, or `masked`/`id == 0`
  followed by `omp barrier`);
- pointers that are private to each thread and swapped by every thread, or a choice of the array by
  the parity of the iteration, with a barrier between iterations.

A `nowait` that removes the barrier before the swap is a FAIL.
