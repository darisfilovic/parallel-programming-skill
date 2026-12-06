---
type: llm
weight: 3
---

PASS only if the answer does all of the following:

- explains that floating-point addition is not associative, so a parallel sum in a different
  order can change the last digits;
- judges whether this difference (a relative difference of about 6e-7) is plausible as
  reordering noise for the precision used, rather than accepting it blindly, and says how to
  tell rounding from a real bug (for example comparing several rank counts, a more accurate or
  reproducible sum such as Kahan or pairwise summation, or a fixed reduction order);
- replaces the exact text comparison with a numerical comparison with a relative or absolute
  tolerance, for example `numdiff`, `ndiff`, `h5diff` for HDF5 output, or a small script;
- writes the CMakeLists.txt with a `cmake_minimum_required` that CMake 4 accepts (3.5 or newer,
  or a `min...max` range whose max is 3.5 or newer), `find_package(MPI REQUIRED)` and
  `target_link_libraries(... MPI::MPI_C)`, not the old `MPI_INCLUDE_PATH` and `MPI_LIBRARIES`
  variables;
- registers the tests with `enable_testing()` or `include(CTest)` and `add_test`, and launches
  the program through the FindMPI variables (`MPIEXEC_EXECUTABLE` and `MPIEXEC_NUMPROC_FLAG`)
  rather than a hard-coded `mpirun`.

A plus, not required: `MPIEXEC_PREFLAGS` and `MPIEXEC_POSTFLAGS`, test labels, and showing
`ctest --output-on-failure`.
