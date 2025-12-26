cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME Xmonit)
project(Xmonit)

SET(CMAKE_CXX_FLAGS_DEBUG "-g")
add_definitions("-Wall -g -w")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -pthread")

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
include(spdlog)

include_directories("./handy")

aux_source_directory("./handy" handy)
aux_source_directory("./" curs)

add_executable(${PROJECT_NAME} ${curs} ${handy})

target_link_libraries(${TARGET_NAME} PRIVATE  atomic spdlog::spdlog stdc++fs)
