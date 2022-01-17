include(FetchContent)

FetchContent_Declare(
    tinyexpr 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/tinyexpr-0.1.0
)

FetchContent_MakeAvailable(tinyexpr)