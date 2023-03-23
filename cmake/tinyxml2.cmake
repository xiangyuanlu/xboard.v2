include(FetchContent)

FetchContent_Declare(
    tinyxml2
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/tinyxml2
)

FetchContent_MakeAvailable(tinyxml2)