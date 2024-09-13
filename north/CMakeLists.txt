

cmake_minimum_required(VERSION 3.16)
project(northplugin)
add_compile_options(-fPIC)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
set(CMAKE_CXX_STANDARD 17)


add_definitions(-DPUSHDIRECT)
add_subdirectory(common)
include(TargetArch)
target_architecture(output_var)

#调试的时候开启，发布的时候注释掉
# add_subdirectory(bnorth)

if(output_var MATCHES "armv5" OR  ( DEFINED X_PRODUCT AND "${X_PRODUCT}" MATCHES "AU02"))
add_subdirectory(mqtt)
add_subdirectory(bnorth)
# add_subdirectory(snmp)
# add_subdirectory(iec61850)
else()
add_subdirectory(nats)
endif()






