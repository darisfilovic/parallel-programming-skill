# Run a command, save its output, and compare the numbers in it with a reference file.
# Variables: LAUNCH (the command, words separated by "|"), OUTFILE, REF, NUMCMP, RTOL, ATOL.
# EXPECT_MISMATCH=ON inverts the check: numcmp must report a mismatch (exit 1), which
# proves the comparison can fail. Any other exit code (usage, I/O error) still fails.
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
if(EXPECT_MISMATCH)
  if(NOT rc EQUAL 1)
    message(FATAL_ERROR "expected numcmp to report a mismatch (exit 1), got ${rc}")
  endif()
elseif(NOT rc EQUAL 0)
  message(FATAL_ERROR "output ${OUTFILE} differs from ${REF} beyond tolerance (numcmp exit ${rc})")
endif()
