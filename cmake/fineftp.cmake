include(FetchContent)

FetchContent_Declare(
    fineftp 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/fineftp-server
)

FetchContent_MakeAvailable(fineftp)