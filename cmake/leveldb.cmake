include(FetchContent)

FetchContent_Declare(
        leveldb
        SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/leveldb
)

FetchContent_MakeAvailable(leveldb)