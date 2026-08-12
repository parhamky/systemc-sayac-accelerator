if(NOT DEFINED TEST_DIR OR NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "TEST_DIR and SOURCE_DIR are required")
endif()
file(MAKE_DIRECTORY "${TEST_DIR}")

set(INPUT "${TEST_DIR}/equivalence_input.txt")
file(WRITE "${INPUT}" "")
foreach(INDEX RANGE 0 519)
    math(EXPR VALUE "(((${INDEX} * 7919) % 60001) - 30000)")
    file(APPEND "${INPUT}" "${VALUE}\n")
endforeach()

function(run_checked LABEL)
    execute_process(
        COMMAND ${ARGN}
        RESULT_VARIABLE RESULT
        OUTPUT_QUIET
        ERROR_VARIABLE STDERR)
    if(NOT RESULT EQUAL 0)
        message(FATAL_ERROR
            "${LABEL} failed (${RESULT})\n${STDERR}")
    endif()
endfunction()

set(WIRED_CLEAN "${TEST_DIR}/wired_clean.txt")
set(CHANNEL_CLEAN "${TEST_DIR}/channel_clean.txt")
run_checked("wired filter"
    "${WIRED_FILTER}" "${INPUT}" "${SOURCE_DIR}/data/coefficients.txt"
    "${WIRED_CLEAN}" "${TEST_DIR}/wired_filter.summary")
run_checked("channel filter"
    "${CHANNEL_FILTER}" "${INPUT}" "${SOURCE_DIR}/data/coefficients.txt"
    "${CHANNEL_CLEAN}" "${TEST_DIR}/channel_filter.summary"
    "${TEST_DIR}/channel_filter.trace.csv")
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
    "${WIRED_CLEAN}" "${CHANNEL_CLEAN}" RESULT_VARIABLE FILTER_DIFFERENT)
if(NOT FILTER_DIFFERENT EQUAL 0)
    message(FATAL_ERROR "Phase 2 and Phase 3 FIR samples differ")
endif()

set(WIRED_2X "${TEST_DIR}/wired_2x.txt")
set(CHANNEL_2X "${TEST_DIR}/channel_2x.txt")
run_checked("wired 2x"
    "${WIRED_DOUBLE}" "${WIRED_CLEAN}" "${WIRED_2X}"
    "${TEST_DIR}/wired_2x.summary")
run_checked("channel 2x"
    "${CHANNEL_DOUBLE}" "${CHANNEL_CLEAN}" "${CHANNEL_2X}"
    "${TEST_DIR}/channel_2x.summary" "${TEST_DIR}/channel_2x.trace.csv")
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
    "${WIRED_2X}" "${CHANNEL_2X}" RESULT_VARIABLE DOUBLE_DIFFERENT)
if(NOT DOUBLE_DIFFERENT EQUAL 0)
    message(FATAL_ERROR "Phase 2 and Phase 3 2x samples differ")
endif()

set(WIRED_HALF "${TEST_DIR}/wired_half.txt")
set(CHANNEL_HALF "${TEST_DIR}/channel_half.txt")
run_checked("wired 0.5x"
    "${WIRED_HALF_EXE}" "${WIRED_CLEAN}" "${WIRED_HALF}"
    "${TEST_DIR}/wired_half.summary")
run_checked("channel 0.5x"
    "${CHANNEL_HALF_EXE}" "${CHANNEL_CLEAN}" "${CHANNEL_HALF}"
    "${TEST_DIR}/channel_half.summary" "${TEST_DIR}/channel_half.trace.csv")
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
    "${WIRED_HALF}" "${CHANNEL_HALF}" RESULT_VARIABLE HALF_DIFFERENT)
if(NOT HALF_DIFFERENT EQUAL 0)
    message(FATAL_ERROR "Phase 2 and Phase 3 0.5x samples differ")
endif()

file(STRINGS "${WIRED_CLEAN}" FILTER_SAMPLES)
file(STRINGS "${WIRED_2X}" DOUBLE_SAMPLES)
file(STRINGS "${WIRED_HALF}" HALF_SAMPLES)
list(LENGTH FILTER_SAMPLES FILTER_COUNT)
list(LENGTH DOUBLE_SAMPLES DOUBLE_COUNT)
list(LENGTH HALF_SAMPLES HALF_COUNT)
if(NOT FILTER_COUNT EQUAL 520 OR
   NOT DOUBLE_COUNT EQUAL 260 OR
   NOT HALF_COUNT EQUAL 1040)
    message(FATAL_ERROR "equivalence output sample counts are incorrect")
endif()

file(WRITE "${TEST_DIR}/equivalence_result.txt"
    "status=PASS\nfilter_samples=${FILTER_COUNT}\n"
    "double_samples=${DOUBLE_COUNT}\nhalf_samples=${HALF_COUNT}\n"
    "comparison=exact_integer\n")
