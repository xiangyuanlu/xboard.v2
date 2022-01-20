include(FetchContent)

FetchContent_Declare(
    abseil 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/abseil-cpp
)

FetchContent_MakeAvailable(abseil)