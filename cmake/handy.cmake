include(FetchContent)
FetchContent_Declare(
    handy 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/handy
)

FetchContent_MakeAvailable(handy)