include(FetchContent)

FetchContent_Declare(
    openssl 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/openssl-1.1.1k
)

FetchContent_MakeAvailable(openssl)