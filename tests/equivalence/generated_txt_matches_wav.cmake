if(NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "TEST_DIR is required")
endif()
file(MAKE_DIRECTORY "${TEST_DIR}")
set(INPUT "${TEST_DIR}/wav_roundtrip_input.txt")
file(WRITE "${INPUT}" "-32768\n-12345\n-1\n0\n1\n12345\n32767\n")
execute_process(COMMAND "${TXT_TO_WAV}" "${INPUT}"
    "${TEST_DIR}/roundtrip.wav" 44100 RESULT_VARIABLE TO_WAV)
if(NOT TO_WAV EQUAL 0)
    message(FATAL_ERROR "TXT-to-WAV generation failed")
endif()
execute_process(COMMAND "${WAV_TO_TXT}" "${TEST_DIR}/roundtrip.wav"
    "${TEST_DIR}/wav_roundtrip_output.txt" RESULT_VARIABLE TO_TXT)
if(NOT TO_TXT EQUAL 0)
    message(FATAL_ERROR "WAV-to-TXT regeneration failed")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
    "${INPUT}" "${TEST_DIR}/wav_roundtrip_output.txt"
    RESULT_VARIABLE DIFFERENT)
if(NOT DIFFERENT EQUAL 0)
    message(FATAL_ERROR "generated TXT samples do not match WAV samples")
endif()
