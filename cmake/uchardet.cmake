include(FetchContent)

set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(
    uchardet 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/uchardet-master
)

FetchContent_MakeAvailable(uchardet)