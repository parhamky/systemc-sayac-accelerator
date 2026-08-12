if(NOT DEFINED SOURCE_DIR OR NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "SOURCE_DIR and TEST_DIR are required")
endif()
file(REMOVE_RECURSE "${TEST_DIR}")
file(MAKE_DIRECTORY "${TEST_DIR}")
set(REBUILD_DIR "${TEST_DIR}/build")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${SOURCE_DIR}" -B "${REBUILD_DIR}"
        -DCMAKE_BUILD_TYPE=Release
        -DSYSTEMC_ROOT=${SYSTEMC_ROOT}
    RESULT_VARIABLE CONFIGURE_RESULT
    OUTPUT_VARIABLE CONFIGURE_OUT
    ERROR_VARIABLE CONFIGURE_ERR)
if(NOT CONFIGURE_RESULT EQUAL 0)
    message(FATAL_ERROR
        "clean configure failed\n${CONFIGURE_OUT}\n${CONFIGURE_ERR}")
endif()
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${REBUILD_DIR}" --parallel 2
        --target phase2_filter_system filter
        phase2_double_speed_system phase2_half_speed_system
        double_speed half_speed txt_to_wav wav_to_txt
    RESULT_VARIABLE BUILD_RESULT
    OUTPUT_VARIABLE BUILD_OUT
    ERROR_VARIABLE BUILD_ERR)
if(NOT BUILD_RESULT EQUAL 0)
    message(FATAL_ERROR "clean build failed\n${BUILD_OUT}\n${BUILD_ERR}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}"
        -DTEST_DIR=${TEST_DIR}/artifacts
        -DSOURCE_DIR=${SOURCE_DIR}
        -DWIRED_FILTER=${REBUILD_DIR}/phase2_filter_system
        -DCHANNEL_FILTER=${REBUILD_DIR}/filter
        -DWIRED_DOUBLE=${REBUILD_DIR}/phase2_double_speed_system
        -DCHANNEL_DOUBLE=${REBUILD_DIR}/double_speed
        -DWIRED_HALF_EXE=${REBUILD_DIR}/phase2_half_speed_system
        -DCHANNEL_HALF_EXE=${REBUILD_DIR}/half_speed
        -P "${SOURCE_DIR}/tests/equivalence/run_equivalence.cmake"
    RESULT_VARIABLE EQUIVALENCE_RESULT
    OUTPUT_VARIABLE EQUIVALENCE_OUT
    ERROR_VARIABLE EQUIVALENCE_ERR)
if(NOT EQUIVALENCE_RESULT EQUAL 0)
    message(FATAL_ERROR
        "artifact regeneration failed\n${EQUIVALENCE_OUT}\n${EQUIVALENCE_ERR}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}"
        -DTEST_DIR=${TEST_DIR}/wav
        -DTXT_TO_WAV=${REBUILD_DIR}/txt_to_wav
        -DWAV_TO_TXT=${REBUILD_DIR}/wav_to_txt
        -P "${SOURCE_DIR}/tests/equivalence/generated_txt_matches_wav.cmake"
    RESULT_VARIABLE WAV_RESULT)
if(NOT WAV_RESULT EQUAL 0)
    message(FATAL_ERROR "clean WAV/TXT regeneration failed")
endif()
