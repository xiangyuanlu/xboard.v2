project(xlib)


# set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# set(CMAKE_C_VISIBILITY_PRESET hidden)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")

add_subdirectory(boarddef)
add_subdirectory(error)
add_subdirectory(template)
add_subdirectory(iotransfer)
add_subdirectory(util)
add_subdirectory(cmdbapi)