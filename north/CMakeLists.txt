

cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
set(CMAKE_CXX_STANDARD 17)

project(northplugin)
add_definitions(-DPUSHDIRECT)

#nats库不能隐藏
#set(CMAKE_CXX_VISIBILITY_PRESET hidden)
#set(CMAKE_C_VISIBILITY_PRESET hidden)

include(TargetArch)
target_architecture(output_var)
if(output_var MATCHES "armv5")
add_subdirectory(mqtt)
else()
add_subdirectory(nats)
endif()

add_subdirectory(iec61850)
add_subdirectory(commom)
add_subdirectory(snmp)

#add_subdirectory(snmp)
#add_subdirectory(public)


