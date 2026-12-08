# Tolerance-based regression tests for an MPI program with CTest.
# The range form keeps CMake 4 happy (it removed compatibility with versions below 3.5)
# and opts in to the policies of every version up to 4.0. 3.20 is needed for
# `ctest --test-dir` and `cmake -E cat`.
cmake_minimum_required(VERSION 3.20...4.0)
project(ctest_tolerance LANGUAGES C)

find_package(MPI REQUIRED COMPONENTS C)
enable_testing()

add_executable(mass mass.c)
target_link_libraries(mass PRIVATE MPI::MPI_C)
find_library(MATH_LIB m)
if(MATH_LIB)
  target_link_libraries(mass PRIVATE ${MATH_LIB})
endif()

add_executable(numcmp numcmp.c)
if(MATH_LIB)
  target_link_libraries(numcmp PRIVATE ${MATH_LIB})
endif()

# Flags given as one string on the command line ("--oversubscribe --bind-to none") become
# separate arguments.
separate_arguments(MPIEXEC_PREFLAGS UNIX_COMMAND "${MPIEXEC_PREFLAGS}")
separate_arguments(MPIEXEC_POSTFLAGS UNIX_COMMAND "${MPIEXEC_POSTFLAGS}")

set(RTOL 1e-12)
set(ATOL 0)
set(REF ${CMAKE_CURRENT_SOURCE_DIR}/reference.txt)

# 3 ranks do not divide the cell count, so the remainder path runs too.
foreach(np 1 2 3 4)
  set(launch ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG} ${np} ${MPIEXEC_PREFLAGS}
             $<TARGET_FILE:mass> ${MPIEXEC_POSTFLAGS})
  list(JOIN launch "|" launch)
  add_test(NAME mass_np${np}
           COMMAND ${CMAKE_COMMAND} -DLAUNCH=${launch} -DOUTFILE=mass_np${np}.out -DREF=${REF}
                   -DNUMCMP=$<TARGET_FILE:numcmp> -DRTOL=${RTOL} -DATOL=${ATOL}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/run_compare.cmake)
  set_tests_properties(mass_np${np} PROPERTIES PROCESSORS ${np})
endforeach()

# The comparison must be able to fail. Each case requires numcmp's exact exit code:
# 1 for a value 1e-9 or 1e-11 off (RTOL is 1e-12) or glued to "=", 2 for no numbers, a NaN or trailing text,
# 3 for a count mismatch.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/no_numbers.txt "total mass unknown\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/nan.txt "total mass nan\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/extra.txt "total mass 2.105835884599240e+03 1\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/glued.txt "total mass=9.9e9\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/trailing.txt "total mass 2.105835884599240e+03 7x\n")
foreach(case "off;${CMAKE_CURRENT_SOURCE_DIR}/reference_off.txt;1"
             "near;${CMAKE_CURRENT_SOURCE_DIR}/reference_near.txt;1"
             "no_numbers;${CMAKE_CURRENT_BINARY_DIR}/no_numbers.txt;2"
             "nan;${CMAKE_CURRENT_BINARY_DIR}/nan.txt;2"
             "count;${CMAKE_CURRENT_BINARY_DIR}/extra.txt;3"
             "glued;${CMAKE_CURRENT_BINARY_DIR}/glued.txt;1"
             "trailing;${CMAKE_CURRENT_BINARY_DIR}/trailing.txt;2")
  list(GET case 0 name)
  list(GET case 1 other)
  list(GET case 2 rc)
  add_test(NAME numcmp_rejects_${name}
           COMMAND ${CMAKE_COMMAND} "-DLAUNCH=${CMAKE_COMMAND}|-E|cat|${REF}"
                   -DOUTFILE=${name}.out -DREF=${other} -DNUMCMP=$<TARGET_FILE:numcmp>
                   -DRTOL=${RTOL} -DATOL=${ATOL} -DEXPECT_RC=${rc}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/run_compare.cmake)
endforeach()

# A failing launch must fail the test even when its output would match.
add_test(NAME launch_failure_fails
         COMMAND ${CMAKE_COMMAND} "-DLAUNCH=${CMAKE_COMMAND}|-E|false" -DOUTFILE=fail.out
                 -DREF=${REF} -DNUMCMP=$<TARGET_FILE:numcmp> -DRTOL=${RTOL} -DATOL=${ATOL}
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/run_compare.cmake)
set_tests_properties(launch_failure_fails PROPERTIES WILL_FAIL TRUE)

# Unit cases for numcmp itself: tolerances, every pair compared, bad input.
add_test(NAME numcmp_unit
         COMMAND ${CMAKE_COMMAND} -DNUMCMP=$<TARGET_FILE:numcmp>
                 -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/numcmp_cases.cmake)
