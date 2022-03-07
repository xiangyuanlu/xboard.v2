include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/nlohmann_json-3.9.1
)

FetchContent_MakeAvailable(nlohmann_json)