cmake_minimum_required(VERSION 3.16)
project(final_oo_spring_1405 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(SYSTEMC_ROOT "" CACHE PATH "Optional SystemC installation root")

set(SYSTEMC_HINTS
    "${SYSTEMC_ROOT}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../systemc-install"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../systemc/install")

find_path(SYSTEMC_INCLUDE_DIR systemc.h
    HINTS ${SYSTEMC_HINTS}
    PATH_SUFFIXES include
    REQUIRED)
find_library(SYSTEMC_LIBRARY systemc
    HINTS ${SYSTEMC_HINTS}
    PATH_SUFFIXES lib lib64 lib-linux64
    REQUIRED)

get_filename_component(SYSTEMC_LIBRARY_DIR "${SYSTEMC_LIBRARY}" DIRECTORY)

function(add_systemc_executable target source)
    add_executable(${target} ${source})
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        include
        src
        sayac
        "${SYSTEMC_INCLUDE_DIR}")
    target_link_libraries(${target} PRIVATE "${SYSTEMC_LIBRARY}")
    target_compile_definitions(${target} PRIVATE SC_ALLOW_DEPRECATED_IEEE_API)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(${target} PROPERTIES
        BUILD_RPATH "${SYSTEMC_LIBRARY_DIR}")
endfunction()

add_systemc_executable(phase2_filter_system
    reference/phase2/filter_main.cpp)
add_systemc_executable(phase2_double_speed_system
    reference/phase2/double_speed_main.cpp)
add_systemc_executable(phase2_half_speed_system
    reference/phase2/half_speed_main.cpp)
add_systemc_executable(filter src/main/filter_main.cpp)
add_systemc_executable(double_speed src/main/double_speed_main.cpp)
add_systemc_executable(half_speed src/main/half_speed_main.cpp)
add_systemc_executable(channel_bus_decode_test
    tests/unit/channel_bus_decode_test.cpp)
add_systemc_executable(transaction_interface_test
    tests/unit/transaction_interface_test.cpp)
add_systemc_executable(target_binding_test
    tests/unit/target_binding_test.cpp)
add_systemc_executable(missing_target_binding_test
    tests/unit/missing_target_binding_test.cpp)
add_systemc_executable(fir_core_test tests/unit/fir_core_test.cpp)
add_systemc_executable(fir_register_target_test
    tests/unit/fir_register_target_test.cpp)
add_systemc_executable(fir_dma_components_test
    tests/unit/fir_dma_components_test.cpp)
add_systemc_executable(legacy_hierarchical_channel_test
    tests/unit/legacy_hierarchical_channel_test.cpp)
add_systemc_executable(arbitration_test tests/unit/arbitration_test.cpp)
add_systemc_executable(timing_trace_test tests/unit/timing_trace_test.cpp)
add_systemc_executable(interrupt_history_test
    tests/unit/interrupt_history_test.cpp)
add_systemc_executable(wired_device_contract_test
    tests/unit/wired_device_contract_test.cpp)
add_systemc_executable(legacy_soc_integration_test
    tests/integration/legacy_soc_integration_test.cpp)
add_systemc_executable(wired_legacy_soc_integration_test
    tests/integration/wired_legacy_soc_integration_test.cpp)
add_systemc_executable(wired_bus_map_test
    tests/unit/wired_bus_map_test.cpp)

add_executable(wav_to_txt tools/wav_to_txt.cpp)
target_compile_options(wav_to_txt PRIVATE -Wall -Wextra -Wpedantic)

add_executable(txt_to_wav tools/txt_to_wav.cpp)
target_compile_options(txt_to_wav PRIVATE -Wall -Wextra -Wpedantic)

add_executable(fir_filter_reference tools/fir_filter.cpp)
target_compile_options(fir_filter_reference PRIVATE -Wall -Wextra -Wpedantic)

add_library(filter_firmware OBJECT software/filter_program.c)
add_library(double_speed_firmware OBJECT software/double_speed_program.c)
add_library(half_speed_firmware OBJECT software/half_speed_program.c)
add_library(processor_hal_bridge STATIC src/internal/processor_hal.cpp)
target_include_directories(processor_hal_bridge PUBLIC include src software)
target_compile_options(processor_hal_bridge PRIVATE -Wall -Wextra -Wpedantic)
foreach(target filter_firmware double_speed_firmware half_speed_firmware)
    target_include_directories(${target} PRIVATE include software)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()

target_sources(phase2_filter_system PRIVATE $<TARGET_OBJECTS:filter_firmware>)
target_sources(filter PRIVATE $<TARGET_OBJECTS:filter_firmware>)
target_sources(legacy_soc_integration_test PRIVATE
    $<TARGET_OBJECTS:filter_firmware>)
target_sources(wired_legacy_soc_integration_test PRIVATE
    $<TARGET_OBJECTS:filter_firmware>)
target_sources(phase2_double_speed_system PRIVATE
    $<TARGET_OBJECTS:double_speed_firmware>)
target_sources(double_speed PRIVATE $<TARGET_OBJECTS:double_speed_firmware>)
target_sources(phase2_half_speed_system PRIVATE
    $<TARGET_OBJECTS:half_speed_firmware>)
target_sources(half_speed PRIVATE $<TARGET_OBJECTS:half_speed_firmware>)
foreach(target
        phase2_filter_system filter
        legacy_soc_integration_test wired_legacy_soc_integration_test
        phase2_double_speed_system double_speed
        phase2_half_speed_system half_speed)
    target_link_libraries(${target} PRIVATE processor_hal_bridge)
endforeach()

# Readable coursework build groups: Phase 3 exposes the presentation-facing
# filter, double_speed, and half_speed executables; Phase 2 stays secondary.
add_custom_target(phase2 DEPENDS
    phase2_filter_system
    phase2_double_speed_system
    phase2_half_speed_system)
add_custom_target(phase3 DEPENDS
    filter
    double_speed
    half_speed)
add_custom_target(processor_programs DEPENDS
    filter_firmware
    double_speed_firmware
    half_speed_firmware)
add_custom_target(project_tools DEPENDS
    wav_to_txt
    txt_to_wav
    fir_filter_reference)

add_executable(c_workload_exact_test
    tests/unit/c_workload_exact_test.cpp
    $<TARGET_OBJECTS:filter_firmware>
    $<TARGET_OBJECTS:double_speed_firmware>
    $<TARGET_OBJECTS:half_speed_firmware>)
target_include_directories(c_workload_exact_test PRIVATE include src software)
target_link_libraries(c_workload_exact_test PRIVATE processor_hal_bridge)
target_compile_options(c_workload_exact_test PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_test(NAME channel_bus_memory_map COMMAND channel_bus_decode_test)
add_test(NAME transaction_interface COMMAND transaction_interface_test)
add_test(NAME channel_address_decode_test COMMAND target_binding_test)
add_test(NAME local_address_translation_test COMMAND target_binding_test)
add_test(NAME unmapped_address_completion_test COMMAND target_binding_test)
add_test(NAME target_binding_and_overlap_test COMMAND target_binding_test)
add_test(NAME missing_target_binding_test COMMAND missing_target_binding_test)
set_tests_properties(missing_target_binding_test PROPERTIES WILL_FAIL TRUE)
add_test(NAME fir_arithmetic_and_saturation_test COMMAND fir_core_test)
add_test(NAME fir_history_test COMMAND fir_core_test)
add_test(NAME fir_history_clear_test COMMAND fir_core_test)
add_test(NAME fir_register_target_test COMMAND fir_register_target_test)
add_test(NAME fir_dma_engine_test COMMAND fir_dma_components_test)
add_test(NAME fir_dma_initiator_test COMMAND fir_dma_components_test)
add_test(NAME fir_dma_both_directions_test COMMAND fir_dma_components_test)
add_test(NAME legacy_hierarchical_channel_test
    COMMAND legacy_hierarchical_channel_test)
add_test(NAME two_initiator_arbitration_test COMMAND arbitration_test)
add_test(NAME three_initiator_arbitration_test COMMAND arbitration_test)
add_test(NAME cpu_vs_fir_dma_arbitration_test COMMAND arbitration_test)
add_test(NAME legacy_dma_vs_cpu_arbitration_test COMMAND arbitration_test)
add_test(NAME round_robin_no_starvation_test COMMAND arbitration_test)
add_test(NAME arbitration_reset_pending_test COMMAND arbitration_test)
add_test(NAME arbitration_error_release_test COMMAND arbitration_test)
add_test(NAME bus_functional_mode_test COMMAND timing_trace_test)
add_test(NAME bus_timed_mode_test COMMAND timing_trace_test)
add_test(NAME transaction_trace_test COMMAND timing_trace_test)
add_test(NAME interrupt_assertion_test COMMAND interrupt_history_test)
add_test(NAME interrupt_clearing_test COMMAND interrupt_history_test)
add_test(NAME repeated_jobs_test COMMAND interrupt_history_test)
add_test(NAME history_preserved_across_chunks_test
    COMMAND interrupt_history_test)
add_test(NAME history_cleared_between_jobs_test
    COMMAND interrupt_history_test)
add_test(NAME reset_during_active_operation_test
    COMMAND interrupt_history_test)
add_test(NAME round_robin_fairness_test COMMAND arbitration_test)
add_test(NAME interrupt_semantics_test COMMAND interrupt_history_test)
add_test(NAME wired_fir_contract_test COMMAND wired_device_contract_test)
add_test(NAME wired_fir_dma_contract_test COMMAND wired_device_contract_test)
add_test(NAME legacy_sayac_dma_mma_pic_integration
    COMMAND legacy_soc_integration_test)
add_test(NAME wired_legacy_sayac_dma_mma_pic_integration
    COMMAND wired_legacy_soc_integration_test)
add_test(NAME wired_bus_map_and_overlap_test COMMAND wired_bus_map_test)
add_test(NAME processor_c_workload_exact_count_and_values
    COMMAND c_workload_exact_test)
add_test(NAME original_sayac_source_identity
    COMMAND "${CMAKE_COMMAND}"
        -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/original_sayac_identity.cmake)
add_test(NAME default_wav_input_is_half_second
    COMMAND "${CMAKE_COMMAND}"
        -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/default_wav_input
        -DWAV_TO_TXT=$<TARGET_FILE:wav_to_txt>
        -DINPUT_WAV=${CMAKE_CURRENT_SOURCE_DIR}/data/noisy.wav
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/default_wav_input.cmake)
add_test(NAME phase2_vs_phase3_exact_equivalence
    COMMAND "${CMAKE_COMMAND}"
        -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/equivalence
        -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DWIRED_FILTER=$<TARGET_FILE:phase2_filter_system>
        -DCHANNEL_FILTER=$<TARGET_FILE:filter>
        -DWIRED_DOUBLE=$<TARGET_FILE:phase2_double_speed_system>
        -DCHANNEL_DOUBLE=$<TARGET_FILE:double_speed>
        -DWIRED_HALF_EXE=$<TARGET_FILE:phase2_half_speed_system>
        -DCHANNEL_HALF_EXE=$<TARGET_FILE:half_speed>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/equivalence/run_equivalence.cmake)
add_test(NAME generated_txt_matches_wav_test
    COMMAND "${CMAKE_COMMAND}"
        -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/wav_roundtrip
        -DTXT_TO_WAV=$<TARGET_FILE:txt_to_wav>
        -DWAV_TO_TXT=$<TARGET_FILE:wav_to_txt>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/equivalence/generated_txt_matches_wav.cmake)
add_test(NAME clean_rebuild_and_artifact_regeneration_test
    COMMAND "${CMAKE_COMMAND}"
        -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/clean_rebuild_test
        -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
        -DSYSTEMC_ROOT=${SYSTEMC_ROOT}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/equivalence/clean_rebuild.cmake)
set_tests_properties(clean_rebuild_and_artifact_regeneration_test
    PROPERTIES TIMEOUT 180)

set_tests_properties(
    channel_bus_memory_map
    transaction_interface
    channel_address_decode_test
    local_address_translation_test
    unmapped_address_completion_test
    target_binding_and_overlap_test
    missing_target_binding_test
    fir_arithmetic_and_saturation_test
    fir_history_test
    fir_history_clear_test
    fir_register_target_test
    fir_dma_engine_test
    fir_dma_initiator_test
    fir_dma_both_directions_test
    legacy_hierarchical_channel_test
    two_initiator_arbitration_test
    three_initiator_arbitration_test
    cpu_vs_fir_dma_arbitration_test
    legacy_dma_vs_cpu_arbitration_test
    round_robin_no_starvation_test
    arbitration_reset_pending_test
    arbitration_error_release_test
    bus_functional_mode_test
    bus_timed_mode_test
    transaction_trace_test
    interrupt_assertion_test
    interrupt_clearing_test
    repeated_jobs_test
    history_preserved_across_chunks_test
    history_cleared_between_jobs_test
    reset_during_active_operation_test
    round_robin_fairness_test
    interrupt_semantics_test
    wired_fir_contract_test
    wired_fir_dma_contract_test
    wired_bus_map_and_overlap_test
    processor_c_workload_exact_count_and_values
    original_sayac_source_identity
    default_wav_input_is_half_second
    PROPERTIES LABELS unit)

set_tests_properties(
    legacy_sayac_dma_mma_pic_integration
    wired_legacy_sayac_dma_mma_pic_integration
    PROPERTIES LABELS integration)

set_tests_properties(
    phase2_vs_phase3_exact_equivalence
    generated_txt_matches_wav_test
    clean_rebuild_and_artifact_regeneration_test
    PROPERTIES LABELS equivalence)
