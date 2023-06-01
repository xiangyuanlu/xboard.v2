cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME syswatch)
project(syswatch)

# set(CMAKE_CXX_STANDARD 11)

SET(CMAKE_CXX_FLAGS_DEBUG "-g")
add_definitions("-Wall -g -w")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -pthread")

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
include(spdlog)

add_subdirectory(Resource)

include_directories("./handy")

aux_source_directory("./handy" handy)
aux_source_directory("./" curs)
aux_source_directory("./pipe" pipe)

# add_definitions(-D OS_LINUX)

add_executable(${PROJECT_NAME} ${curs} ${handy} ${pipe})

include(cinatra)
include(asio)
target_link_libraries(${TARGET_NAME} PRIVATE resource_ini atomic spdlog::spdlog cinatra asio stdc++fs)


