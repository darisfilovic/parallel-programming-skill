# Changelog

All notable changes to this project are documented in this file.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- A README inside the plugin folder, which plugin directories show as the description.
- MapReduce: a reference on grouping and aggregating by key (hash shuffle with `MPI_Alltoallv`,
  combiner, load balance, hash or sort, when to use a framework), a tested MPI word count, and an eval
  case in which a gather to rank 0 limits the speedup. Based on the 2004 paper and current sources;
  measured on one node only.
- How to run AddressSanitizer when it crashes inside `MPI_Init` because of UCX.

### Changed

- The skill asks for less work (a better algorithm) before serial tuning and threads, with a new
  section in the reference on parallel algorithms.
- The limit on timing in the skill covers whole scripts, not only single runs.

## [0.1.0] - 2026-12-27

First public release.

### Added

- The `parallel-programming` skill: a workflow (model, prepare, measure, change, verify),
  correctness rules, where the book is outdated, and five references: performance models,
  measuring run time, development workflow, memory correctness and MPI correctness. It also
  triggers on memory-error and data-race tasks in C, C++ and Fortran code.
- Tested examples in the skill (`examples/`): OpenMP wall-clock timing, an MPI 64-bit
  reduction, Valgrind and AddressSanitizer checks, and tolerance-based MPI tests with CMake
  and CTest. `scripts/check.sh` and CI build and run them; CI installs Open MPI and Valgrind.
- Plugin and marketplace manifests with a placeholder `parallel-programming` skill.
- A plugin icon: three running track lanes that form the letter P.
- A README for new users with images (sources in `docs/images/src/`), and `CONTRIBUTING.md` for
  development.
- Project infrastructure: license, notice, security policy, git hooks, local check script and CI.
- Regression tests for the check scripts, including their failure modes.
- `scripts/setup-dev.sh` to enable the git hooks in a fresh clone.
- Eval suite for `claude plugin eval` with thirteen cases from the planning and fundamentals
  material: scaling laws, theoretical peak, energy, memory scaling, reporting speedups, timing,
  MPI timing and reductions, memory correctness with Valgrind (also under MPI), project
  planning, and tolerance-based tests with CMake and CTest.
- `scripts/eval-regex-check.mjs`, run by `scripts/check.sh`: checks every regex grader against
  sample answers that must pass and must fail.
- Chapter 3 material (performance limits and profiling): references on memory bandwidth,
  arithmetic intensity, the roofline and machine balance, and on profiling (Callgrind, perf,
  likwid, Intel Advisor, clock frequency, peak memory), with the points where the book is
  outdated or wrong. Four tested examples: a triad bandwidth kernel, a roofline calculator,
  portable peak-memory measurement and a Callgrind hot-spot check. Five eval cases.
- `scripts/skill-description-check.sh`, run by `scripts/check.sh`: fails when a skill
  description is missing, empty or longer than 1024 characters, which the plugin validator
  does not check.
- A negative eval case: a Python profiling question must not load the skill.
- Chapter 4 material (data design and performance models): a data layout reference
  (contiguous multidimensional arrays in C, C++ and Fortran, AoS, SoA and AoSoA, cache lines
  and the three Cs, streaming stores and gathers) and new sections in the performance models
  reference (counting bytes, compressed sparse layouts, the ECM model, network messages),
  with the points where the book is outdated or wrong. Three tested examples: contiguous 2D
  allocation with a Fortran view of the same block, AoS versus SoA versus AoSoA timing, and
  cache conflict misses. Five eval cases and a negative case for JavaScript data layout.
- CI installs gfortran for the Fortran interop example.
- Chapter 5 material (parallel algorithms and patterns): references on global sums (accuracy
  versus bitwise reproducibility, threads, MPI, GPUs) and on parallel algorithms (complexity
  versus real cost, spatial hashing, prefix sums), with the mistakes in the book's code. Three
  tested examples: global sums with OpenMP and MPI, spatial hashing for AMR neighbors and
  sorting, and prefix sums with an order-preserving filter. Five eval cases and a negative
  case for summing floats in Python.
- Chapter 6 material (vectorization): a reference on checking what the compiler really
  vectorized, why loops stay scalar, `omp simd` clauses, flags, 512-bit defaults, one binary for
  several CPUs and intrinsics, with the points where the book is outdated or wrong. Three tested
  examples: loops with conditions, loop dependences, and compensated sums with AVX2, AVX-512 and
  vector extensions chosen at run time (AVX-512 compiled, not run). The SIMD examples are also
  tested with clang when it is installed. Five eval cases and a negative case for NumPy.
- Chapter 7 material (OpenMP): a reference on data scope, barriers and `nowait`, schedules, measured
  construct costs, false sharing, first touch and binding, high-level OpenMP, tasks and finding
  races, with the mistakes in the book's code. Four tested examples: data scope in C and Fortran,
  a stencil from loop-level to high-level OpenMP, a split stencil called by a whole team, and a
  task-based sum. Five eval cases and a negative case for Python threads. Two cases ask for
  a program that is built and run, which the eval sandbox does not always allow. NUMA effects are
  described but were not measured. The reference also separates first touch from page faults in a
  timed loop, and compares `masked` with a thread number test for gcc and clang.
- Chapter 8 material (MPI): a reference on deadlocks and buffering, collectives, uneven scatter and
  gather, user-defined reductions, ghost cells, datatypes, process grids, hybrid MPI and OpenMP with
  binding, and finding bugs, with the mistakes in the book's code. Four tested examples: safe
  exchanges with a shim that exposes hidden deadlocks, uneven scatter and gather, 2D and 3D ghost
  cells of any width, and a hybrid stencil with overlapped communication. They were run with Open
  MPI 4.1 and 6.0 and with MPICH 4.2. Five eval cases.
- Material from chapters 9 to 13, 15 and 16: references on GPU design (when a port pays off, limits,
  data movement, several GPUs, profiling), GPU programming (OpenMP target, OpenACC, CUDA, HIP,
  OpenCL, SYCL, Kokkos, RAJA), Slurm jobs with checkpoints, and parallel files (MPI-IO, HDF5,
  Lustre). Four tested examples: a CUDA and an OpenMP target stencil, both run on an NVIDIA GPU, a
  Slurm job that stops on a signal and requeues itself, and collective MPI-IO of a block array. The
  HIP, OpenACC, OpenCL, SYCL, Kokkos, RAJA and HDF5 sections come from documentation, not from runs.
- Six behavior evals in which Claude changes real code, and a negative case for PyTorch.
- Race checks of the OpenMP examples with ThreadSanitizer and Archer. They are skipped with a
  message where clang, libomp or Archer is missing; CI installs and requires them.
- Temporal blocking: a section in the performance limits reference and a tested example with
  overlapped tiles.

### Changed

- The skill's description asks for it to be loaded first, also for small requests on parallel code.
- The skill compares a request with the best CPU alternative and leads with the result, gives the
  reason for the split of the data, builds temporal blocking when a stencil limited by bandwidth must
  be faster, and limits the time spent on tuning.
- The design case of the evals scores memory, time and split separately.
- `SKILL.md` is now a method: understand, prepare, measure, design, implement, prove and report, with
  rules against invented numbers and APIs, checks per kind of change, and a list of traps. Detailed
  rules moved to the references, the notes on the book to `references/book-changes.md`.

### Fixed

- The GPU speedup reporting grader accepts answers that name the hardware without its release year,
  and the compiler flags without the compiler name.
- The compensated sum examples reject `-ffinite-math-only`, which deletes their infinity check.
- The roofline and scaling-law graders accept correct answers they used to fail: a justified
  side scenario, and any real overhead as the reason why measured speedups are lower.
- The commit-message scan accepts GitHub's mention escape (`@` followed by a zero-width
  space) in Dependabot and merge messages, which made CI fail on main after a Dependabot
  merge. Every other hidden character is still rejected.
- The commit-message scan allows the `.claude` directory name, as it already allowed
  `.claude-plugin`, so a merge commit that names it no longer fails CI on main.
- The regex grader check finds eval cases the way the eval runner does (dot-named and nested
  cases, case.yaml), reads only an unambiguous frontmatter subset, checks only tracked files,
  and no longer skips itself when the suite directory is missing.
- Regex graders no longer pass valgrind wrapped around mpirun, a 32-bit MPI_INT sum, a 2.3 kWh
  figure as the break-even, or numbers embedded in longer ones, and no longer fail prose that
  warns against -ffast-math.
- The hidden-Unicode, privacy, forbidden-file and commit-message checks fail closed: a scan
  error is now a failure instead of a clean result.
- The staged scans read the index instead of the working tree.
- The privacy allowlist is applied per match, so an allowed placeholder no longer hides real
  data on the same line.
- Every gitignored path is rejected, even when force-added. Secret names match with any prefix
  and in non-ASCII paths. Core dumps are ignored without blocking sources such as `core.c`.
- Content scans read every file as text, so `.gitattributes` or a NUL byte can no longer hide a
  file from them.
- The pre-push hook refuses pushes the checks do not cover: commits other than HEAD, and
  uncommitted or untracked files.
- The commit-message check scans comment lines and merge commits for attribution, rejects
  invisible characters, ignores only git's exact `git commit -v` block, and no longer misses
  attribution in very large messages.
- The hidden-Unicode scan covers all format characters, including the Unicode tag characters
  used for ASCII smuggling, plus C1 controls, line separators and variation selectors.
- Forbidden-name matching works on paths that are not valid UTF-8. `--staged` refuses to run
  while `.gitignore` has unstaged changes.
- The privacy scan catches home paths with dots and Windows profile paths.
- A corrupt HEAD or a missing repository fails closed instead of passing.
- CI installs every tool with integrity verification: SHA-256 for release binaries, and a
  committed npm lockfile.
