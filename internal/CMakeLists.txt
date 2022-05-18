cmake_minimum_required(VERSION 3.16)

project(internal_p)

set(CMAKE_CXX_STANDARD 17)

add_compile_options(-fPIC)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
add_definitions(-DPUSHDIRECT)


add_subdirectory(pkg)
add_subdirectory(appmgr)
add_subdirectory(app)