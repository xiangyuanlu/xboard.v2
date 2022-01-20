include(FetchContent)

FetchContent_Declare(
    spdlog 
    SOURCE_DIR ${PROJECT_SOURCE_DIR}/../../../../../third_party/spdlog
)

FetchContent_MakeAvailable(spdlog)