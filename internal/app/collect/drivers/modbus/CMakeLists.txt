cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME modbus_agent)
project(modbus_agent)
set(CMAKE_BUILD_TYPE Debug)

add_compile_options(-fPIC)

# link_directories("./")

set(CMAKE_MODULE_PATH "/home/xbrother/Development/xboard.v2/xboard.v2/internal/app/collect/drivers/pkg/cmake;${CMAKE_MODULE_PATH}")
include(openxlsx)

add_library(${TARGET_NAME} SHARED)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_include_directories(
        ${TARGET_NAME}
        PUBLIC
        "./"
        "../pkg"
        "../../../../../pkg")

target_sources(${TARGET_NAME} PRIVATE
        ./modbus.cpp
        ./modbus_spots_commands_builder.cpp
        ./modbus_agent_builder.cpp
        ./modbus_agent.cpp
        ./protocol/modbus_rtu_packet.cpp
        ../pkg/board_builder.cpp
        ../pkg/board_manager.cpp
        ../pkg/agent_manager.cpp
        ../pkg/agent.cpp
        ../pkg/spot_build.cpp
        ../pkg/spot_parse.cpp
        ../../../../../pkg/template/load_template.cpp
        ../../../../../../drivers/pkg/checkers/check.cc
        ../../../../../../drivers/pkg/parsers/codecmanger.cc
        ../../../../../../drivers/pkg/parsers/codec.cc)
        


target_link_libraries(${TARGET_NAME} PUBLIC OpenXLSX-static)










