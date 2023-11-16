include(FetchContent)

FetchContent_Declare(
    iconv 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/libiconv-1.17
)

FetchContent_MakeAvailable(iconv)