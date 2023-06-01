include(FetchContent)

FetchContent_Declare(
    prometheus 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/prometheus-cpp
)

FetchContent_MakeAvailable(prometheus)