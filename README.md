# parallel: an HPC engineer inside Claude Code

![Parallel code that is right, then fast. A Claude Code plugin for C, C++ and Fortran with SIMD,
OpenMP, MPI and GPUs.](docs/images/banner.png)

[![CI](https://github.com/darisfilovic/parallel-programming-skill/actions/workflows/ci.yml/badge.svg)](https://github.com/darisfilovic/parallel-programming-skill/actions/workflows/ci.yml)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache_2.0-blue)](LICENSE)

Your OpenMP loop compiles, runs and prints a number. With this plugin, Claude checks that the number
is right, finds what limits the speed, fixes that, and shows you the time before and after.

We think it is the best parallel programming skill you can give Claude Code today. Read on and judge.

## Install in 30 seconds

Inside Claude Code, run these two commands:

```text
/plugin marketplace add darisfilovic/parallel-programming-skill
/plugin install parallel@parallel-programming-skill
```

Then ask for what you need in plain words:

```text
This solver is too slow. Make it faster on this machine.
```

Claude loads the skill by itself when the task involves C, C++ or Fortran performance, threads, MPI
or a GPU. To load it yourself, type `/parallel:parallel-programming`.

## It finds the bug you did not ask about

![A request to add an option to hist.c. Claude adds it, then also fixes a data race that counted only
266,965 of 1,000,000 values, and a timer that added up the time of all threads.](docs/images/race.png)

This is shortened from a recorded test run. The program had a data race and a wrong timer, and the
request mentioned neither.

## It makes the program faster

![Run time of the delivered heat solver. Without the plugin: 12 runs, median 185 ms. With the plugin:
10 finished runs, median 60 ms.](docs/images/speed.png)

Claude alone already took this solver from about 6.1 s to a median of 185 ms. With the plugin the
median was 60 ms, **about 3 times faster again**. Plain loops stop at the limit of memory bandwidth.
In 8 of the 10 runs the skill got Claude to add temporal blocking, so the grid passes through memory
far less often.

### How this was measured

- Model: Claude Haiku, 2000 x 2000 grid, 100 steps, one desktop CPU. Times come from each run's report.
- The runs with the plugin date from after temporal blocking became part of the skill. Two further
  runs ended without a timing and are not shown.
- We used this case while improving the skill, so expect a smaller gain on some of your programs. In
  our tests with an MPI deadlock, for example, Claude found the problem with and without the plugin.
- The case is in [`do-speed-up-heat`](plugins/parallel/evals/do-speed-up-heat), so you can run it.

## What Claude reads before it touches your code

![Four entries from the Traps section of SKILL.md: every rank sends first, first touch, silent fallback,
and a GPU speedup against one CPU core.](docs/images/traps.png)

The rules in [`SKILL.md`](plugins/parallel/skills/parallel-programming/SKILL.md) also cover honesty:

> No speedup, bandwidth or run time without a measurement or a formula with its inputs. Label each
> number as measured or estimated.

And GPU ports that will not pay off:

> If the request does not win, say so before anything else, also in the final report, and propose what
> will.

## Things to ask

| You want to | Try this prompt |
| --- | --- |
| Speed up a program | `Profile this and make it faster. Keep the results identical.` |
| Find a race | `The result changes with the number of threads. Why?` |
| Fix a hang | `This MPI program works on a small grid and hangs on a big one.` |
| Decide on a GPU | `Is it worth porting this loop to CUDA?` |
| Plan a project | `Design a 3D wave solver for 4 nodes. Estimate memory and run time first.` |
| Run on a cluster | `Write a Slurm script with checkpoint and restart for this code.` |

## What is inside

| Area | Covers |
| --- | --- |
| CPU | SIMD, OpenMP, cache and data layout, first touch, thread binding |
| Cluster | MPI, hybrid MPI and OpenMP, Slurm, checkpoints, MPI-IO, HDF5, Lustre |
| GPU | CUDA, HIP, OpenCL, SYCL, OpenACC, OpenMP target, Kokkos, RAJA |
| Measuring | roofline, STREAM, perf, Callgrind, likwid, Nsight, scaling laws |
| Correctness | race checks, sanitizers, Valgrind, tolerance tests, reproducible sums |

- **18 reference guides.** Claude opens only the ones your task needs.
- **[30 example projects](plugins/parallel/skills/parallel-programming/examples)** with their own
  tests. CI builds and tests the CPU and MPI ones on every change. The parts CI cannot run, such as
  CUDA, are marked.
- **55 eval cases** that compare Claude with and without the plugin.

Of the HPC skills we found on GitHub in December 2026, this is the only one that ships both: example
projects tested in CI, and evals that compare the model with and without the skill.

## Questions

**Do I need a GPU or a cluster?** A laptop with a C compiler is enough to start. Claude reports what
it could not test on your machine and gives you the command to test it elsewhere.

**Does it send my code anywhere?** The plugin is text and example code. It has no hooks, no servers
and no telemetry. Claude Code itself works as it always does.

**Where does the method come from?** It follows *Parallel and High Performance Computing* by Robey
and Zamora, checked against current standards. We keep a
[list of the places where the book is outdated](plugins/parallel/skills/parallel-programming/references/book-changes.md).

**How do I update or remove it?** Run `/plugin` and pick `parallel`.

## Help it grow

If it catches a race or saves you a day of profiling, **star the repo** so the next person with a
hanging `MPI_Send` can find it. If Claude gets something wrong,
[open an issue](https://github.com/darisfilovic/parallel-programming-skill/issues) with the prompt and
the code. To work on the skill, see [CONTRIBUTING.md](CONTRIBUTING.md).

[Apache License 2.0](LICENSE). Attributions are in [NOTICE](NOTICE).
