include(FetchContent)

FetchContent_Declare(
    asio 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/asio-1.18.2
)

FetchContent_MakeAvailable(asio)