include(FetchContent)

FetchContent_Declare(
    libiec61850
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/libiec61850-1.5
)

FetchContent_MakeAvailable(libiec61850)