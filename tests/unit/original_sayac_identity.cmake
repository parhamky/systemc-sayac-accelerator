if(NOT DEFINED SOURCE_DIR)
    message(FATAL_ERROR "SOURCE_DIR is required")
endif()

function(require_sha RELATIVE_PATH EXPECTED_SHA)
    file(SHA256 "${SOURCE_DIR}/${RELATIVE_PATH}" ACTUAL_SHA)
    if(NOT ACTUAL_SHA STREQUAL EXPECTED_SHA)
        message(FATAL_ERROR
            "${RELATIVE_PATH} differs from the supplied SAYAC source\n"
            "expected=${EXPECTED_SHA}\nactual=${ACTUAL_SHA}")
    endif()
endfunction()

require_sha("sayac/Bus.h"
    "9bf92151b2ac2240e590be310eedf2cfd8fa78acce56b223e55cbf10cf8362b7")
require_sha("sayac/DMA.cpp"
    "44d1ec2529fa3da4ffe9dce457f5caecef62330e88140b7ff90a5f04cd26bb8c")
require_sha("sayac/MatMulAcc.cpp"
    "b62357f8d018f746164e79a6f7ee999f4670f04013243d8939dddb6f6380b8ac")
