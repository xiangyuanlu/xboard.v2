cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME testDriver)
project(testDriver)
add_executable(${TARGET_NAME})


target_sources(${TARGET_NAME} PRIVATE test.cpp
        ../modbus/modbus_agent.cpp
        ../modbus/modbus_spots_commands_builder.cpp
        ../pkg/board_builder.cpp
        ../pkg/board_manager.cpp
        ../pkg/worker_manager.cpp)

target_include_directories(
        ${TARGET_NAME}
        PUBLIC
        "../pkg"
        "../modbus"
        "../../../../../pkg/")



target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)


target_link_libraries(${TARGET_NAME} PRIVATE  pthread dl)