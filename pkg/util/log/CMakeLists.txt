cmake_minimum_required(VERSION 3.16)
project(log_pkg)

add_compile_options(-fPIC)

set(TARGET_NAME log_pkg)
add_library(log_pkg SHARED)
#add_library(log_pkg_static STATIC)

target_sources(${TARGET_NAME} PRIVATE 
"log.cpp"
)

#set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../cmake")

#include(spdlog)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../"
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party"
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/spdlog/include"
)