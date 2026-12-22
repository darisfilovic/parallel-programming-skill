# Development workflow for parallelizing a code

## Contents

- Plan: prepare, profile, plan, implement, commit
- Regression tests with a tolerance
- CMake and CTest for MPI programs
- Choosing a parallel model

## Plan: prepare, profile, plan, implement, commit

Use this cycle for every parallelization project, small steps at a time.

1. **Prepare** before touching the algorithm:
   - put the code in version control (git) in a shared repository, with code review;
   - save reference ("gold standard") output from the current serial code for several inputs;
   - write a regression test suite around those references (next section);
   - check memory correctness (Valgrind, sanitizers): see `memory-correctness.md`;
   - build with at least two compilers (for example GCC and Clang) with warnings on;
   - make the build portable (CMake), not tied to one machine.
2. **Profile** to find where the time goes before choosing what to parallelize. Do not guess.
3. **Plan** from the profile and the requirements:
   - problems larger than one node's memory need distributed memory: MPI;
   - shared-memory threading (OpenMP) or GPUs can be added later, within a node;
   - estimate the possible gain first (`performance-models.md`).
4. **Implement** one kernel or loop at a time.
5. **Commit** after each step that passes the tests, in small commits.

## Regression tests with a tolerance

- Parallel runs add floating-point numbers in a different order. Addition is not associative,
  so the last digits change with the rank or thread count. Exact text comparison of output is
  the wrong test.
- Compare numbers with a relative and an absolute tolerance. Tools: `numdiff`, `ndiff`,
  `h5diff --relative` for HDF5 files, or a small comparison program.
- Choose the tolerance from the precision and the operation: summing `n` doubles in a different
  order can change the result by roughly `n x 1e-16` relative in the worst case, usually far
  less. A difference of `1e-7` relative in double precision is suspicious; in single precision
  it is normal.
- To tell rounding from a bug: compare several rank counts (differences should stay tiny and
  not grow with the count), switch to a more accurate sum (Kahan or pairwise summation, or a
  fixed reduction order, see `global-sums.md`) and see whether the spread shrinks, and run with
  sanitizers.
- Never use `-ffast-math` or `-Ofast` in a build whose results you test: it lets the compiler
  reorder and drop IEEE semantics, NaN and Inf checks.

## CMake and CTest for MPI programs

- `cmake_minimum_required(VERSION 3.20...4.0)`: CMake 4 removed compatibility with versions
  below 3.5, so old `VERSION 2.8` or `3.0` lines now fail. The range form sets policies up to
  the upper version. Raise the lower bound to the oldest CMake you test with (3.20 here for
  `ctest --test-dir`).
- `find_package(MPI REQUIRED COMPONENTS C)` and `target_link_libraries(app PRIVATE MPI::MPI_C)`.
  Do not set global `CMAKE_C_FLAGS` or `include_directories` by hand.
- Launch tests with the variables FindMPI provides:
  `${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG} <n> ${MPIEXEC_PREFLAGS} $<TARGET_FILE:app>
  ${MPIEXEC_POSTFLAGS}`, and set the test property `PROCESSORS <n>`.
- Pass `-DMPIEXEC_PREFLAGS=--oversubscribe` on small Open MPI machines; MPICH needs nothing.
  Split a multi-word value with `separate_arguments(MPIEXEC_PREFLAGS UNIX_COMMAND ...)`.
- Make the comparison able to fail: add tests that require a mismatch, and give the
  comparison tool distinct exit codes (mismatch, bad input) so a broken input cannot pass as
  the expected mismatch.

Tested example: `examples/ctest-tolerance/` (1, 2 and 4 ranks against a reference, `numcmp`,
negative test).

## Choosing a parallel model

| Need | Start with |
| --- | --- |
| More memory or cores than one node | MPI |
| Loop-level speedup on one node, little code change | OpenMP threads, then `omp simd` |
| Data-parallel kernels with high arithmetic intensity | GPU (CUDA, HIP, SYCL, OpenMP offload, Kokkos) |
| A large existing MPI code on fat nodes | MPI plus OpenMP inside each rank |

Vectorize the serial code first (`vectorization.md`): it multiplies with every other level.
