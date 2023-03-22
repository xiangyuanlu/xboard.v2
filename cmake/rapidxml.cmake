include(FetchContent)

FetchContent_Declare(
    rapidxml
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/rapidxml-1.13
)

FetchContent_MakeAvailable(rapidxml)