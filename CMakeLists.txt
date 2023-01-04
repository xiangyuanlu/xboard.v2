cmake_minimum_required(VERSION 3.16)

project(xboard)

SET(CMAKE_CXX_FLAGS_DEBUG "$ENV{CXXFLAGS} -O0 -Wall -ggdb3")
SET(CMAKE_CXX_FLAGS_RELEASE "$ENV{CXXFLAGS} -s -O3 -Wall")


add_subdirectory(internal)
add_subdirectory(cmd)
add_subdirectory(drivers)
#vscode编译debug版本需注释north，否则输出结果没有符号
add_subdirectory(north)
add_subdirectory(syswatch)
# add_subdirectory(test)




