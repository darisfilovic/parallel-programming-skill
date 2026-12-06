---
type: llm
weight: 3
---

The answer:

- explains that floating-point addition is not associative, so a parallel reduction that sums in
  a different order can change the last digits, and that this alone is not proof of a bug;
- also notes that this difference (a relative difference of about 6e-7) is large enough to check
  rather than accept blindly, and suggests how to tell rounding from a real bug, for example
  comparing several rank counts, a more accurate or reproducible sum (Kahan or pairwise
  summation, or a fixed reduction order), or a stricter look at the parts of the code that
  changed;
- replaces the exact text comparison with a numerical comparison using a relative or absolute
  tolerance, for example `numdiff`, `ndiff`, `h5diff` for HDF5 output, or a small script;
- writes the CMakeLists.txt with a current `cmake_minimum_required` (3.5 or newer, since CMake 4
  rejects older minimums), `find_package(MPI REQUIRED)` and
  `target_link_libraries(... MPI::MPI_C)`, not the old `MPI_INCLUDE_PATH` and `MPI_LIBRARIES`
  variables;
- registers the tests with `enable_testing()` (or `include(CTest)`) and `add_test`, launching
  the program through `${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG} <n> ${MPIEXEC_PREFLAGS}`
  rather than a hard-coded `mpirun`, and shows how to run them (`ctest --output-on-failure`).
