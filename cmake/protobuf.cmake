include(FetchContent)

FetchContent_Declare(
    protobuf 
    #SOURCE_DIR  ${CMAKE_CURRENT_LIST_DIR}/../third_party/protobuf-3.18.1/cmake/
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/grpc/third_party/protobuf/cmake
)
set(protobuf_BUILD_TESTS OFF)

FetchContent_MakeAvailable(
    protobuf
)