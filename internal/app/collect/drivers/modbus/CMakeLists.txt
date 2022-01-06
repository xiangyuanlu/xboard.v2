cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME modbus_agent)
project(modbus_agent)

add_library(${TARGET_NAME} SHARED)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_include_directories(
        ${TARGET_NAME}
        PUBLIC
        "./"
        "../pkg"
        "../../../../../pkg")

target_sources(${TARGET_NAME} PRIVATE
        ./modbus_agent.cpp
        ./modbus_spots_commands_builder.cpp
        ./modbus_worker_builder.cpp
        ./modbus_worker.cpp
        ./protocol/modbus_rtu_packet.cpp
        ../pkg/board_builder.cpp
        ../pkg/board_manager.cpp
        ../pkg/worker_manager.cpp
        ../pkg/worker.cpp
        ../../../../../pkg/template/load_template.cpp)











