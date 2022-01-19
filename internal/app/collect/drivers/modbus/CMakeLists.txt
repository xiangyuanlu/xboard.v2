cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME modbus_agent)
project(modbus_agent)
set(CMAKE_BUILD_TYPE Debug)

add_compile_options(-fPIC)

set(DRIVERS_PKG_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../pkg")
set(XBOARD_PKG_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../pkg")

set(CMAKE_MODULE_PATH "${DRIVERS_PKG_PATH}/cmake;${CMAKE_MODULE_PATH}")
include(openxlsx)

add_library(${TARGET_NAME} SHARED)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_include_directories(
        ${TARGET_NAME}
        PUBLIC
        "./"
        "${DRIVERS_PKG_PATH}/"
        "${XBOARD_PKG_PATH}/")

target_sources(${TARGET_NAME} PRIVATE
        "modbus.cpp"
        "modbus_spots_commands_builder.cpp"
        "modbus_agent_builder.cpp"
        "modbus_agent.cpp"
        "protocol/modbus_rtu_packet.cpp"
        )
        
add_subdirectory(${DRIVERS_PKG_PATH} drivers_pkg.out)

target_link_libraries(${TARGET_NAME} PUBLIC driver_pkg OpenXLSX-static)










