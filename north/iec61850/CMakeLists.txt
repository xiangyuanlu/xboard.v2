set(TARGET_NAME iec61850_northor)

add_library(${TARGET_NAME} MODULE)
include(openxlsx)
target_sources(${TARGET_NAME} PRIVATE
                             ./iec_resource_manager.cpp
                             ./iec_61850_server.cpp
                             ./iec_61850_center.cpp
                             ./interface.cpp
                             ../util/north_util.cpp
                             ../../internal/pkg/util/valuetrans.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(61850)
include(XLib)
include(asio)
include(cinatra)
include(nlohmann_json)
include(abseil)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)


target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5"
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../common"
"${CMAKE_CURRENT_LIST_DIR}/include"
"${CMAKE_CURRENT_LIST_DIR}/../foundation"
)

target_link_libraries(${TARGET_NAME} PUBLIC
    platform_pkg
    atomic
    xlib::utils
    cinatra
    asio
    common
    iec61850
    OpenXLSX::OpenXLSX
    nlohmann_json
    absl::strings
    absl::str_format
)


set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/package/iec61850")

