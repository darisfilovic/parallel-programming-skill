# OpenMP on CPUs: correct, then scalable

## Contents

- [Order of work](#order-of-work)
- [Shared or private](#shared-or-private)
- [Barriers and nowait](#barriers-and-nowait)
- [Schedules](#schedules)
- [What the constructs cost](#what-the-constructs-cost)
- [False sharing](#false-sharing)
- [First touch and binding](#first-touch-and-binding)
- [High-level OpenMP](#high-level-openmp)
- [Tasks](#tasks)
- [Finding races](#finding-races)
- [Versions](#versions)
- [Mistakes in the book's text and code](#mistakes-in-the-books-text-and-code)

Numbers marked "measured" come from one desktop CPU with gcc 16 and 6 bound threads. Use them as
orders of magnitude. Accurate sums: `global-sums.md`. Scans and filters: `parallel-algorithms.md`.
SIMD inside threads: `vectorization.md`.

## Order of work

1. Get a serial reference result and a profile.
2. Put `parallel for` on the outermost loop of the hot nest, with `default(none)`.
3. Check the result for 1, 2, 3 and more threads than iterations, then check for races.
4. Measure speedup and efficiency. Stop here if memory bandwidth is the limit: fewer barriers do
   not add bandwidth.
5. If barriers or region starts cost time (short loops, many iterations), merge regions, then
   remove barriers one at a time, with the tests and the race check after each step.

## Shared or private

Decide by where a variable is declared, not by "stack or heap". A stack variable of the function
that starts the region is shared; a heap block is reachable by every thread that has the pointer.

| Variable | Inside the construct |
| --- | --- |
| declared before the region | shared |
| declared inside the region | private |
| index of the loop that belongs to `omp for` (all of them with `collapse(n)`) | private |
| other loop index declared before the region | C and C++: **shared**. Fortran `do`: private |
| `static`, file scope, Fortran `save` or module variable | shared |
| Fortran local with an initial value (`integer :: n = 0`) | shared: it has `save` implicitly |
| automatic variable of a function called in the region | private |

- Use `default(none)` and list what is shared. The compiler then rejects a forgotten variable.
- Declare temporaries and loop indices inside the loop; then no clause is needed.
- `private(x)` starts **uninitialized** and is lost at the end. `firstprivate` copies the value in;
  `lastprivate` copies the value of the last iteration out.
- In a reduction the private copy starts at the identity of the operator, not at your value: 0 for
  `+`, the smallest `int` for `max`. Do not test it as an error flag inside the region.
- A function called in a region ("orphaned") takes no clauses. To give the team one array, let one
  thread allocate it and hand out the pointer:

```c
double *block;                          /* private pointer, declared inside the region */
#pragma omp single copyprivate(block)
block = malloc(n * sizeof *block);      /* then check it on every thread */
```

A `static` pointer also works, but it breaks when two teams run the function at the same time.

- After an error all threads must leave together. A thread that returns alone leaves the others
  waiting in the next barrier.

Tested examples: `examples/omp-scope/` (every row of the table), `examples/omp-split-stencil/`
(private and shared work arrays, allocation failure in a team).

## Barriers and nowait

- Barrier at the end: `parallel`, `for`, `sections`, `single`, `workshare`. No barrier: `masked`,
  `critical`, `atomic`, `task`. No construct except `parallel` has one at its start.
- A barrier makes writes visible to other threads. It does not write caches back to DRAM; the
  hardware keeps caches coherent.
- `nowait` between two loops is safe if the second loop reads only what the **same** iteration of the
  first wrote, and the schedules are consistent (OpenMP 5.2, 4.4.5): same directive, same parallel
  region, same iteration count and the same `schedule(static)` or `schedule(static, chunk)`. Write
  the schedule: without the clause it is implementation defined.
- `nowait` is wrong if the next loop reads neighbors (`b[i-1]`), or if anything reads a `reduction`
  result before the next barrier.
- A pointer swap between sweeps needs a barrier **on both sides**. The end of `omp for` gives the
  first. `omp single` gives the second; `if (id == 0)` and `masked` do not. The bug hides behind
  long loops: measured on a small grid, every run was wrong.
- `masked` and `if (omp_get_thread_num() == 0)` do the same job, and neither has a barrier. gcc 16
  makes the same code for both; clang 18 calls its runtime for `masked`: 3 to 5 ns per encounter
  against 2 ns (measured). Choose for speed only in an innermost loop, and there move it out.
- `critical` without a name is one global lock for the whole program. Give each a name.

## Schedules

- `static`: equal work per iteration, first touch, `nowait`. Lowest cost.
- `static, 1` or a small chunk: work that grows or shrinks steadily. Adjacent writes then share
  cache lines.
- `dynamic, chunk`: work you cannot predict, or cores of different speed (performance and efficiency
  cores). Default chunk is 1; choose one that runs for many microseconds.
- `guided`: like dynamic with fewer handouts; poor when the first iterations are the expensive ones.
- Triangular loop, 6 threads, measured: serial 10.7 ms, `static` 3.5 ms, `static, 1`,
  `dynamic, 16` and `guided` 2.0 to 2.1 ms.

## What the constructs cost

Measured with 6 threads (2 threads in parentheses):

| Construct | Cost |
| --- | --- |
| empty `parallel` region, threads already running | 4 us (3 us) |
| `barrier` | 2 us (1.5 us) |
| empty `task` | 0.8 us (0.2 to 0.4 us) |
| contended `atomic` update, per update and thread | 60 ns (23 ns) |
| contended `critical`, per entry and thread | 400 ns (85 ns) |

- Runtimes keep the threads alive between regions, so a region costs little more than two barriers.
  Do not expect large gains from merging regions alone.
- A loop needs a runtime of many times 4 us to be worth a region. Keep small problems serial with
  `if(n > LIMIT)`.
- Stencil, 6 threads, measured (ms, the same work in each row):

| Grid | Serial | `parallel for` | One region, `omp for` | High level |
| --- | --- | --- | --- | --- |
| 52 x 52, 100000 sweeps | 114 | 459 | 437 | 232 |
| 202 x 202, 20000 sweeps | 354 | 154 | 153 | 109 |
| 2002 x 2002, 100 sweeps | 276 | 157 | 150 | 149 |

Tiny grid: threads lose in every form. Medium: fewer barriers gain 30 %. Large: bandwidth is the
limit and the style does not matter.

## False sharing

Threads that write different variables on one cache line pass the line back and forth. Per-thread
counters side by side: 2.2 ns per increment; padded to a line: 0.2 ns (measured).

- Best: a local variable, written to the shared array once at the end, or `reduction`.
- Otherwise pad: `struct { _Alignas(64) double v; }`; 128 bytes on Apple silicon.
- One write per thread to a shared array is harmless.

## First touch and binding

- Linux places a page on the NUMA node of the thread that first writes it, not where `malloc` is
  called. Initialize with the same `schedule(static)` and the same bounds as the compute loops.
  `calloc` does not help: large blocks stay untouched until the first write.
- First touch and page faults are two effects. Initialize **every** array, the output too, before the
  timer starts. In a vector add `c = a + b` with 1.9 GB in total and an untouched `c`, the first pass
  took 63 to 69 ms and later passes 46 to 49 ms; with `c` touched every pass took 46 to 48 ms
  (measured, one node). There, serial and parallel initialization of `a` and `b` gave the same
  later passes, so a gain on one node is not a NUMA gain.
- `schedule(dynamic)` in the compute loop destroys the match between threads and pages.
- Threads must stay where their pages are:

```sh
export OMP_NUM_THREADS=64 OMP_PLACES=cores OMP_PROC_BIND=spread   # close: neighbors share a cache
export OMP_DISPLAY_AFFINITY=true                                 # prints where each thread runs
```

- `OMP_CPU_BIND` (in the book) is not an OpenMP variable and is ignored without a message. With gcc
  the book's settings still bind, because libgomp turns binding on when `OMP_PLACES` is set. Do not
  rely on that; check with `OMP_DISPLAY_AFFINITY` and `OMP_DISPLAY_ENV=true`.
- Check the nodes with `numactl --hardware` and the pages with `numastat -p <pid>`. With one NUMA node
  there is nothing to gain. If serial initialization cannot be changed, `numactl --interleave=all`
  is the fallback.
- Under MPI or a batch system the launcher also binds. Set one of them, then verify.
- NUMA effects were not measured here: the test machine has a single node.

## High-level OpenMP

One parallel region around the whole time loop; each thread computes its bounds once and owns its
part of the arrays, like an MPI rank with shared memory.

```c
#pragma omp parallel default(none) shared(g)
{
    int t = omp_get_thread_num(), p = omp_get_num_threads();
    size_t n = g->nj - 2;                 /* interior rows; rows 0 and nj - 1 are boundaries */
    size_t lo = 1 + n * (size_t)t / (size_t)p, hi = 1 + n * ((size_t)t + 1) / (size_t)p;
    /* first touch: the same rows, plus the boundary rows for the first and the last thread */
    init_rows(g, t == 0 ? 0 : lo, t == p - 1 ? g->nj : hi);
#pragma omp barrier
    double *x = g->x, *y = g->y;          /* private pointers: each thread swaps its own */
    for (int it = 0; it < iters; it++) {
        sweep(x, y, lo, hi);
        double *tmp = x; x = y; y = tmp;
#pragma omp barrier                       /* the only synchronization per iteration */
    }
}
```

- Compute `n * t` in `size_t`. With `int` it overflows at large sizes and thread counts.
- Take `p` inside the region. `omp_get_max_threads()` can be larger than the team.
- Every thread must meet every barrier: no barrier inside `if (id == 0)`, no early `return`.
- Work arrays that only one thread needs become private and small: one row instead of a full grid.
- I/O, MPI calls and allocation need `single` or `masked` plus a barrier where others use the result.
- It costs more tests and gives up `schedule(dynamic)`. Use it where barriers show in the profile.

Tested example: `examples/omp-stencil/` (four versions, equal bit for bit, race check).

## Tasks

- For recursion, linked structures and irregular work. For plain loops use `for` or `taskloop`.
- One thread creates the tree inside `parallel` + `single`; idle threads run the tasks.
- Stop creating tasks when a piece of work takes less than about 10 to 100 us, and call a plain
  serial function there.
- `final(expr)` means "from here on run everything in this task on the same thread". It belongs on
  **small** sizes: `final(n <= CUTOFF)`. With the test reversed only the first tasks run in parallel;
  `omp_in_final()` shows it. `final` does not replace the serial function: the runtime still handles
  every task below the cutoff, and a recursion down to one element stays slower than serial code.
- A variable that a task writes for its parent needs `shared` (locals are `firstprivate` in a task),
  and the parent must `taskwait` before it reads the value or returns.
- A pairwise sum whose tree depends only on `n` gives the same bits for any thread count.
- Deep recursion on worker threads: raise `OMP_STACKSIZE`. It does not change the first thread, whose
  stack comes from `ulimit -s`. With gcc on Linux the workers also take `ulimit -s` as their default.

Tested example: `examples/omp-tasks/` (cutoff, sizes that are not powers of two, task count).

## Finding races

- A right answer proves nothing. Vary the thread count, use small sizes, and put a short sleep into
  the thread that others must wait for: a missing barrier then fails every time.
- ThreadSanitizer needs clang with libomp **and Archer**, which reports barriers and tasks to it.
  Results on the example stencil:

| Setup | Correct code | Missing barrier |
| --- | --- | --- |
| gcc and libgomp | false reports | reports |
| clang, Archer not loaded | false reports | reports |
| clang, Archer loaded | 0 reports | 2 reports |

- Archer should load by itself, but on Ubuntu 24.04 libomp did not find it, without a message. Set
  the path and make sure it answers "Archer detected OpenMP application with TSan":

```sh
clang -g -O1 -fopenmp -fsanitize=thread app.c -o app
export OMP_TOOL_LIBRARIES="$(clang -print-resource-dir)/../../libarcher.so" ARCHER_OPTIONS=verbose=1
export TSAN_OPTIONS=ignore_noninstrumented_modules=1
OMP_NUM_THREADS=4 ./app
```

- It finds races only in code that runs, with the input you give it. Reusable rules:
  `examples/archer.mk`.
- Intel Inspector is discontinued. Helgrind and DRD do not understand libgomp's barriers either.
- Time lost in barriers and region starts: Linaro MAP (formerly Allinea and Arm MAP), VTune, or
  `perf record -g` (look for `gomp_*` and `__kmp_*`).

## Versions

- `_OPENMP` gives the date: 201511 is 4.5, 201811 is 5.0, 202011 is 5.1, 202111 is 5.2, 202411 is
  6.0. gcc 16 reports 202111. It says what the compiler claims, not that every feature works.
- `masked` came with 5.1 (gcc 12); `master` is deprecated. For older compilers use
  `if (omp_get_thread_num() == 0)`.
- Loops may use pointers and random access iterators (3.0), `!=` and range-based `for` (5.0).

## Mistakes in the book's text and code

Do not copy these from chapter 7 or its companion code.

- Listing 7.15 swaps the pointers on thread 0 without a barrier after it (a race). Listing 7.16 has
  the barrier. Listing 7.10 adds to timers that are never set to zero.
- Listing 7.23 (task sum) has `final(nsize > 10)` reversed, so at most two threads work. It also skips
  elements unless `n` is a power of two: 1000 ones give 512.
- Listing 7.21 (Kahan) stores the bounds in `int` although the length is `long`, and its `static`
  variables make it unsafe for two teams.
- Figure 7.7 says that all loop indices are private. In C that holds only for the loops of the
  directive.
- Wrong names: `OMP_CPU_BIND` (is `OMP_PROC_BIND`), `omp_set_threads` (is `omp_set_num_threads`),
  `#pragma do for` for Fortran (is `!$omp do`).
