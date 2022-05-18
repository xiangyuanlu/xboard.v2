include(FetchContent)

FetchContent_Declare(
        sqlite3
        SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/sqlite_single
)

FetchContent_MakeAvailable(sqlite3)