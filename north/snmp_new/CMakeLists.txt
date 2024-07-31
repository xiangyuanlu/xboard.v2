
set(TARGET_NAME snmp_northor)
add_library(${TARGET_NAME} MODULE)

# 屏蔽函数符号
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)

target_sources(${TARGET_NAME} PRIVATE
./snmpdef/snmp_define.cpp
./mib_file.cpp
./snmp_file_manager.cpp
./mib_manager.cpp
./snmp_service.cpp
./snmp_center.cpp
./interface.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(openxlsx)
include(libxlsxwriter)
include(asio)
include(snmp++)
include(XLib)
include(nlohmann_json)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/robin-hood-hashing/src/include"
)

target_link_libraries(${TARGET_NAME} PRIVATE
    platform_pkg
    xlib::utils
    nlohmann_json
    snmp++_static
    OpenXLSX::OpenXLSX
    xlsxwriter
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/package/snmp")
# set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

