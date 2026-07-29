cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec61850_driver)

# set(CMAKE_CXX_VISIBILITY_PRESET default)

# set(CMAKE_C_VISIBILITY_PRESET default)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE
        "iec61850.cpp"
        "iec61850_board.cpp"
        "iec61850_agent.cpp"
        "iec61850_blob_manager.cpp"
        "iec61850_command_builder.cpp"
        "iec61850_board_manager.cpp"
        "iec61850_thread_scheduler.cpp"
        "protocol/iec61850_command.cpp"
        "protocol/iec61850model.cpp"
        "protocol/tarball.cpp"
        "protocol/business/iec61850basebusiness.cpp"
        "protocol/connection/iec61850connection.cpp"
        "protocol/connection/iec61850singleconnection.cpp"
        "protocol/business/iec61850report.cpp"
        "protocol/business/iec61850reportpool.cpp"
        "protocol/business/comtrade_blob_base.cpp"
        "protocol/business/iec61850filecontrollor.cpp"
        "protocol/business/ftpfilecontrollor.cpp"
        "protocol/business/modbus_tcp_client.cpp"
        "protocol/business/iec61850controllor.cpp"
        "protocol/business/settingGroupManager.cpp"
        "protocol/business/iec61850writecontrollor.cpp"
        "protocol/business/iec61850reader.cpp"
       )

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(61850)
include(XLib)
include(asio)
include(cinatra)
include(nlohmann_json)
find_package(CURL REQUIRED)


target_include_directories(${TARGET_NAME} PRIVATE
# "${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5"
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/protocol"
"${CMAKE_CURRENT_LIST_DIR}/protocol/business"
"${CMAKE_CURRENT_LIST_DIR}/protocol/connection"

# "${CMAKE_CURRENT_LIST_DIR}/../../third_party"
# "${CMAKE_CURRENT_LIST_DIR}/../../pkg/util"
)


target_link_libraries(${TARGET_NAME} PRIVATE
       drivers::foundation
       fmt::fmt
       hal
       iec61850
       CURL::libcurl
       pthread
       platform_pkg
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/plugins")

