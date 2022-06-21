include(FetchContent)

FetchContent_Declare(
    iconvpp 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/iconvpp
)

FetchContent_MakeAvailable(iconvpp)