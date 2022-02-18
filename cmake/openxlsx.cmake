include(FetchContent)

FetchContent_Declare(
    openxlsx 
    SOURCE_DIR ${PROJECT_SOURCE_DIR}/../third_party/OpenXLSX-0.3.3
)

FetchContent_MakeAvailable(openxlsx)