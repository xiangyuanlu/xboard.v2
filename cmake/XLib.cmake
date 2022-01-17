include(FetchContent)

FetchContent_Declare(
    xlib 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../pkg/
)

FetchContent_MakeAvailable(xlib)