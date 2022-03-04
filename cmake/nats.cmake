include(FetchContent)

FetchContent_Declare(
    nats 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/nats
)

FetchContent_MakeAvailable(nats)