include(FetchContent)

FetchContent_Declare(
    xlsxwriter
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/libxlsxwriter
)

FetchContent_MakeAvailable(xlsxwriter)