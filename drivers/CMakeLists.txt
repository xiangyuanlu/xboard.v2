cmake_minimum_required(VERSION 3.16)
project(drivers)

add_compile_options(-fPIC)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")


set(CMAKE_CXX_STANDARD 17)

add_subdirectory(foundation)

set(CMAKE_CXX_VISIBILITY_PRESET hidden)

set(CMAKE_C_VISIBILITY_PRESET hidden)


add_subdirectory(snmp)


set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../dist/plugins")

add_subdirectory(modbus)
add_subdirectory(lecs)
add_subdirectory(iio)
add_subdirectory(santak)
add_subdirectory(virtual)
add_subdirectory(assets)
add_subdirectory(universe)
add_subdirectory(http)
# add_subdirectory(iec61850)
# add_subdirectory(localos)
# add_subdirectory(iec104)
