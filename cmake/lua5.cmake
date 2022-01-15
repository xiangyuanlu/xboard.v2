include(FetchContent)

FetchContent_Declare(
    lua5 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/lua-5.3.6
)

FetchContent_MakeAvailable(lua5)