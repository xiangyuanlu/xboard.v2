set(TARGET_NAME iec61850_northor)

add_library(${TARGET_NAME} MODULE)
include(openxlsx)
target_sources(${TARGET_NAME} PRIVATE
                             ./iec_61850_server.cpp
                             ./iec_61850_center.cpp
                             ./iec_resource_manager.cpp
                             ./interface.cpp
                             ../util/north_util.cpp
                             ../../internal/pkg/util/valuetrans.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(libiec61850)
include(XLib)
include(asio)
include(cinatra)
include(nlohmann_json)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)


target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5"
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../commom"
"${CMAKE_CURRENT_LIST_DIR}/include"
"${CMAKE_CURRENT_LIST_DIR}/../foundation"
)

target_link_libraries(${TARGET_NAME} PUBLIC
    platform_pkg
    atomic
    xlib::utils
    cinatra
    asio
    commom
    iec61850
    OpenXLSX::OpenXLSX
    nlohmann_json
)


set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/package/iec61850")

