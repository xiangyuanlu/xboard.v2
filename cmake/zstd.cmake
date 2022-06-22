include(FetchContent)

FetchContent_Declare(
    zstd
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/zstd/build/cmake/lib
)

FetchContent_MakeAvailable(zstd)
