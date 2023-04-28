include(FetchContent)

FetchContent_Declare(
    rapidcsv
    SOURCE_DIR ${PROJECT_SOURCE_DIR}/../third_party/rapidcsv
)

FetchContent_MakeAvailable(rapidcsv)