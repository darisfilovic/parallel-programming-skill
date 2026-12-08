# Unit cases for numcmp: each runs it on small files and requires an exact exit code.
# Variables: NUMCMP (the binary), WORKDIR (a writable directory).
foreach(var NUMCMP WORKDIR)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "numcmp_cases.cmake: ${var} is not set")
  endif()
endforeach()

function(check name expect)
  execute_process(COMMAND "${NUMCMP}" ${ARGN} RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
  if(NOT rc STREQUAL "${expect}")
    message(SEND_ERROR "${name}: expected exit ${expect}, got ${rc}")
  endif()
endfunction()

function(put name text)
  file(WRITE "${WORKDIR}/${name}" "${text}")
endfunction()

put(one.txt "1\n")
put(two.txt "2\n")
put(zero.txt "0\n")
put(tiny.txt "1e-15\n")
put(base.txt "1.0 5.0\n")
put(near_miss.txt "1.00000000001 5.0\n")
put(within.txt "1.0000000000005 5.0\n")
put(second_off.txt "1.0 5.000001\n")
put(inf.txt "inf\n")

# 4097 numbers: one more than numcmp accepts.
string(REPEAT "1 " 4097 many)
put(many.txt "${many}\n")

# Relative tolerance: 1e-11 off fails at 1e-12, 5e-13 off passes. The scale is the larger
# magnitude: 1 vs 2 is within 0.6 relative to 2, not to 1.
check(near_miss 1 "${WORKDIR}/base.txt" "${WORKDIR}/near_miss.txt" 1e-12 0)
check(within 0 "${WORKDIR}/base.txt" "${WORKDIR}/within.txt" 1e-12 0)
check(scale_is_max 0 "${WORKDIR}/one.txt" "${WORKDIR}/two.txt" 0.6 0)
# Absolute tolerance decides near zero.
check(atol_pass 0 "${WORKDIR}/zero.txt" "${WORKDIR}/tiny.txt" 1e-12 1e-14)
check(atol_zero 1 "${WORKDIR}/zero.txt" "${WORKDIR}/tiny.txt" 1e-12 0)
# Every pair is compared, not only the first.
check(second_pair 1 "${WORKDIR}/base.txt" "${WORKDIR}/second_off.txt" 1e-12 0)
# Bad input: Inf, too many numbers, negative tolerance, argument count, missing file.
check(inf 2 "${WORKDIR}/inf.txt" "${WORKDIR}/one.txt" 1e-12 0)
check(too_many 2 "${WORKDIR}/many.txt" "${WORKDIR}/many.txt" 1e-12 0)
check(negative_tol 2 "${WORKDIR}/one.txt" "${WORKDIR}/one.txt" -1 0)
check(too_few_args 2 "${WORKDIR}/one.txt" "${WORKDIR}/one.txt" 1e-12)
check(too_many_args 2 "${WORKDIR}/one.txt" "${WORKDIR}/one.txt" 1e-12 0 extra)
check(missing_file 2 "${WORKDIR}/does-not-exist.txt" "${WORKDIR}/one.txt" 1e-12 0)
