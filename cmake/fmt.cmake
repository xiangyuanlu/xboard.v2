include(FetchContent)

FetchContent_Declare(
    fmt
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/fmt-8.1.1
)

FetchContent_MakeAvailable(fmt)