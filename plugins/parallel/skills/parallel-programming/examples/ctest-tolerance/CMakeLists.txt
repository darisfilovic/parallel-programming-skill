# Tolerance-based regression tests for an MPI program with CTest.
# The range form keeps CMake 4 happy (it removed compatibility with versions below 3.5)
# and opts in to the policies of every version up to 4.0.
cmake_minimum_required(VERSION 3.16...4.0)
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

set(RTOL 1e-12)
set(ATOL 0)
set(REF ${CMAKE_CURRENT_SOURCE_DIR}/reference.txt)

foreach(np 1 2 4)
  set(launch ${MPIEXEC_EXECUTABLE} ${MPIEXEC_NUMPROC_FLAG} ${np} ${MPIEXEC_PREFLAGS}
             $<TARGET_FILE:mass> ${MPIEXEC_POSTFLAGS})
  list(JOIN launch "|" launch)
  add_test(NAME mass_np${np}
           COMMAND ${CMAKE_COMMAND} -DLAUNCH=${launch} -DOUTFILE=mass_np${np}.out -DREF=${REF}
                   -DNUMCMP=$<TARGET_FILE:numcmp> -DRTOL=${RTOL} -DATOL=${ATOL}
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/run_compare.cmake)
  set_tests_properties(mass_np${np} PROPERTIES PROCESSORS ${np})
endforeach()

# The comparison must be able to fail: this reference is off by 1e-9 relative.
add_test(NAME numcmp_detects_difference
         COMMAND ${CMAKE_COMMAND} "-DLAUNCH=${CMAKE_COMMAND}|-E|cat|${REF}" -DOUTFILE=off.out
                 -DREF=${CMAKE_CURRENT_SOURCE_DIR}/reference_off.txt
                 -DNUMCMP=$<TARGET_FILE:numcmp> -DRTOL=${RTOL} -DATOL=${ATOL}
                 -DEXPECT_MISMATCH=ON -P ${CMAKE_CURRENT_SOURCE_DIR}/run_compare.cmake)
