include(FetchContent)

FetchContent_Declare(
    sol2 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/sol2-3.2.2
)

FetchContent_MakeAvailable(sol2)