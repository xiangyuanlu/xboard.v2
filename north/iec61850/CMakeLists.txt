set(TARGET_NAME iec61850_northor)

add_library(${TARGET_NAME} MODULE)
include(openxlsx)
target_sources(${TARGET_NAME} PRIVATE 
                             ./iec_61850_server.cpp 
                             ./iec_61850_server_mgr.cpp 
                             ./iec_61850_center.cpp
                             ./interface.cpp
                             ../util/north_util.cpp
                             ../../internal/pkg/util/valuetrans.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(libiec61850)
include(XLib)
include(asio)
include(cinatra)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5" 
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../public"
"${CMAKE_CURRENT_LIST_DIR}/include"
)

target_link_libraries(${TARGET_NAME} PUBLIC 
    platform_pkg
    atomic
    xlib::utils
    cinatra
    asio
    public
    iec61850
    OpenXLSX::OpenXLSX
)


set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

