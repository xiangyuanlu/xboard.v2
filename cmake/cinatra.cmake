include(FetchContent)

FetchContent_Declare(
    cinatra 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/cinatra-0.1.0
)

FetchContent_MakeAvailable(cinatra)