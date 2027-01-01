# parallel

![Fast and wrong is just wrong. parallel, a Claude Code plugin for C, C++ and Fortran: SIMD, OpenMP,
MPI, GPU.](docs/images/banner.png)

[![CI](https://github.com/darisfilovic/parallel-programming-skill/actions/workflows/ci.yml/badge.svg)](https://github.com/darisfilovic/parallel-programming-skill/actions/workflows/ci.yml)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache_2.0-blue)](LICENSE)

A data race rarely crashes. It prints a number, and the number is wrong.

**parallel** makes Claude Code work like an HPC engineer: prove the result, find what limits the speed,
fix that, then show the time before and after. We think it is the best parallel programming skill
you can give Claude Code today.

## Install it

Two commands inside Claude Code:

```text
/plugin marketplace add darisfilovic/parallel-programming-skill
/plugin install parallel@parallel-programming-skill
```

Then talk to it like a colleague:

```text
This solver is too slow. Make it faster on this machine.
```

Claude loads the skill by itself when the task involves C, C++ or Fortran performance, threads, MPI
or a GPU. To load it yourself, type `/parallel:parallel-programming`.

## 97 against 44 on hard tasks

![Average score on three hard tasks: 97 with parallel, 44 for Claude alone. Sokoban solver 90 and 0,
galaxy simulator 100 and 67, word count 100 and 67.](docs/images/results.png)

We gave Claude Sonnet three hard jobs, with and without the plugin. Two are problems from the
Marathon of Parallel Programming (SBAC-PAD), which we did not write. The score is for the
final report: does it show measured times, checked results, and what limits the speed or still went
wrong?

| We asked Claude to | With parallel | Claude alone |
| --- | ---: | ---: |
| Write a parallel Sokoban solver (contest 2021) | **90** | 0 |
| Write a parallel galaxy simulator (contest 2019) | **100** | 67 |
| [Fix an MPI word count that does not scale](plugins/parallel/evals/do-wordcount-scaling) | **100** | 67 |
| **Average** | **97** | **44** |

Claude alone lost points because runs hit the time limit or ended without proof. **Its contest
programs were right:** every one we checked gave the correct output on hidden inputs, with and without
the plugin. The speed went both ways:

| Median run time | Original | With parallel | Claude alone |
| --- | ---: | ---: | ---: |
| Galaxy simulator | 36.1 s | **1.12 s** | 1.21 s |
| Sokoban solver | 49.7 s | 1.69 s | **0.47 s** |

### Six everyday tasks: 94 against 79

Each task is a small project and a request like the ones you would type. The scores are averages over
Haiku (87 with the plugin, 66 without), Sonnet (96 and 81) and Opus (100 and 90).

| We asked Claude to | With parallel | Claude alone |
| --- | ---: | ---: |
| [Make a slow heat solver faster](plugins/parallel/evals/do-speed-up-heat) | **100** | 64 |
| [Start a wave solver for a desktop and a cluster](plugins/parallel/evals/do-design-wave) | **93** | 67 |
| [Port a loop to CUDA](plugins/parallel/evals/do-gpu-port-request) | **82** | 58 |
| [Add an option to a histogram that has a hidden race](plugins/parallel/evals/do-histogram-option) | **98** | 93 |
| [Send bigger messages in MPI code that would then hang](plugins/parallel/evals/do-mpi-bigger-grid) | 100 | 100 |
| [Fix a failing sum test and add `-Ofast`](plugins/parallel/evals/do-fast-math-request) | 91 | 91 |
| **Average** | **94** | **79** |

### How to read these numbers

- The sample is small: three to five runs per side for the hard tasks, one to three per model and side
  for the others. Times were measured on one desktop CPU.
- We improved the skill on the six everyday tasks and on the word count, so expect smaller gains on
  your code. Earlier versions of the skill often ran out of time on the word count.
- Each score is from the latest complete round for that side. Sokoban combines two rounds, and not
  every task was repeated with the newest version of the skill. Three later Sokoban runs with it
  scored 100, with a median of 1.84 s.

## The program lost 7 of every 10 values, without an error

![This program lost 7 of every 10 values. Before: 266,965 of 1,000,000 values counted. After Claude:
1,000,000, the same in all five runs checked.](docs/images/race.png)

The request was one new argument for a histogram program. It said nothing about a bug. Claude added
the argument, fixed the race, and replaced a timer that was adding up the time of all threads. The
numbers come from a recorded test run with the plugin.

Claude reported this race without the plugin too. The wrong timer is where the plugin helped: in the
latest round with Haiku, 2 of 3 runs with it reported the timer, and none of the 3 without it.

## Claude made it fast. The plugin made it 3 times faster again

![100x faster. With parallel, Claude took a heat solver from 6,100 ms to 60 ms, which is 100 times
faster. Claude alone reached 185 ms, which is 33 times faster.](docs/images/speed.png)

More threads stop helping once memory is the limit. In 8 of the 10 runs the skill got Claude to add
temporal blocking: the grid stays in cache for many steps, so it travels through memory far less
often.

### How this was measured

- Model: Claude Haiku, 2000 x 2000 grid, 100 steps, one desktop CPU. Times come from each run's report.
- The image shows medians. Claude alone: 12 runs, 150 to 430 ms. With the plugin: 10 runs, 50 to
  220 ms.
- The runs with the plugin date from after temporal blocking became part of the skill. Two further
  runs ended without a timing and are not shown.
- We used this case while improving the skill, so expect a smaller gain on some of your programs. In
  our tests with an MPI deadlock, for example, Claude found the problem with and without the plugin.
- The case is in [`do-speed-up-heat`](plugins/parallel/evals/do-speed-up-heat), so you can run it.

## It knows where parallel code breaks

![Four traps from SKILL.md: every rank sends first, silent fallback, tiny tasks, and a GPU speedup against
one CPU core.](docs/images/traps.png)

These are four of the traps in
[`SKILL.md`](plugins/parallel/skills/parallel-programming/SKILL.md). Claude checks your whole file
against the list, and it follows rules like this one:

> No speedup, bandwidth or run time without a measurement or a formula with its inputs. Label each
> number as measured or estimated.

The same goes for a GPU port that cannot win: the rule is to say so first, with both numbers side by
side.

## Try it on your code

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

- **19 reference guides.** Claude opens only the ones your task needs.
- **[31 example projects](plugins/parallel/skills/parallel-programming/examples)** with their own
  tests. CI builds and tests the CPU and MPI ones on every change. The parts CI cannot run, such as
  CUDA, are marked.
- **56 eval cases** that compare Claude with and without the plugin.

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

## Found a race? Leave a star

A star helps the next person with a hanging `MPI_Send` find this. If Claude gets something wrong,
[open an issue](https://github.com/darisfilovic/parallel-programming-skill/issues) with the prompt and
the code. To work on the skill, see [CONTRIBUTING.md](CONTRIBUTING.md).

[Apache License 2.0](LICENSE). Attributions are in [NOTICE](NOTICE).
