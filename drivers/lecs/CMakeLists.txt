cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME lecs_agent)
project(lecs_agent)

add_library(${TARGET_NAME} SHARED)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_include_directories(
        ${TARGET_NAME}
        PUBLIC
        "./"
        "../pkg"
        "../../../../../pkg")

target_sources(${TARGET_NAME} PRIVATE
        ./lecs.cpp
        ./lecs_spots_commands_builder.cpp
        ./lecs_agent_builder.cpp
        ./lecs_agent.cpp
        ./protocol/lecs_packet.cpp
        ../pkg/board_builder.cpp
        ../pkg/board_manager.cpp
        ../pkg/agent_manager.cpp
        ../pkg/agent.cpp
        ../../../../../pkg/template/load_template.cpp)
target_link_libraries(${TARGET_NAME} PUBLIC spdlog)

