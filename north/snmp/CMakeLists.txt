
set(TARGET_NAME snmp_northor)
# add_library(${TARGET_NAME})
add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE
"snmpdef/mib_define.cpp"
"mib_file.cpp"
"mib_manager.cpp"
"snmp_service.cpp"
"snmp_center.cpp"
"interface.cpp"
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(openxlsx)
include(asio)
include(snmp++)
include(fmt)
include(abseil)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../foundation"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/rapidjson-1.1.0/include"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../public"
)

target_link_libraries(${TARGET_NAME} PRIVATE
    north::shared_resource
    platform_pkg
    atomic
    # handy_s
    asio
    public
    pthread
    snmp++_static
    # fmt::fmt
    OpenXLSX::OpenXLSX
    # absl::strings
    # absl::time
    # absl::flat_hash_map
    # absl::str_format
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

