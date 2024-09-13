include(FetchContent)

set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(
    fineftp 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/fineftp-server
)

FetchContent_MakeAvailable(fineftp)