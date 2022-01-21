include(FetchContent)

FetchContent_Declare(
    spdlog 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/spdlog
)

FetchContent_MakeAvailable(spdlog)