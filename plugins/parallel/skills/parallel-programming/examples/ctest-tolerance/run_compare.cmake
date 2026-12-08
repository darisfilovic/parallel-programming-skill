# Run a command, save its output, and compare the numbers in it with a reference file.
# Variables: LAUNCH (the command, words separated by "|"), OUTFILE, REF, NUMCMP, RTOL, ATOL.
# EXPECT_RC (default 0) is the numcmp exit code the test requires: 1 proves that a value
# mismatch is caught, 2 and 3 that bad input is rejected. Any other code fails the test.
foreach(var LAUNCH OUTFILE REF NUMCMP RTOL ATOL)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "run_compare.cmake: ${var} is not set")
  endif()
endforeach()
string(REPLACE "|" ";" launch "${LAUNCH}")
execute_process(COMMAND ${launch} OUTPUT_FILE "${OUTFILE}" RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "command failed (${rc}): ${launch}")
endif()
execute_process(COMMAND "${NUMCMP}" "${OUTFILE}" "${REF}" "${RTOL}" "${ATOL}" RESULT_VARIABLE rc)
if(NOT DEFINED EXPECT_RC)
  set(EXPECT_RC 0)
endif()
if(EXPECT_RC EQUAL 0 AND NOT rc EQUAL 0)
  message(FATAL_ERROR "output ${OUTFILE} differs from ${REF} beyond tolerance (numcmp exit ${rc})")
elseif(NOT rc EQUAL EXPECT_RC)
  message(FATAL_ERROR "expected numcmp exit ${EXPECT_RC}, got ${rc}")
endif()
