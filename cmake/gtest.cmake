include(FetchContent)

FetchContent_Declare(
    gtest
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/googletest
)

FetchContent_MakeAvailable(gtest)