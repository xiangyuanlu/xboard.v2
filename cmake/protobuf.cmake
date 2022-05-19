include(FetchContent)

set(protobuf_BUILD_TESTS OFF)
set(BUILD_SHARED_LIBS ON)

FetchContent_Declare(
    protobuf 
    SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../third_party/grpc/third_party/protobuf/cmake
    # SOURCE_SUBDIR cmake
)

FetchContent_MakeAvailable(protobuf)
