cmake_minimum_required(VERSION 3.16)

set(TARGET_NAME loadmqtt)

project(${TARGET_NAME})

add_executable(${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE main.cpp
                ../../internal/pkg/proto/north/north.pb.cc
                ../../internal/pkg/proto/common/common.pb.cc)



set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../cmake;${CMAKE_MODULE_PATH}")

include(XLib)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party" 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/third_party/protobuf/src"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/mosquitto-2.0.14/include/"
"${CMAKE_CURRENT_LIST_DIR}/../util"
)

target_link_directories(${TARGET_NAME} PRIVATE 
"${CMAKE_CURRENT_LIST_DIR}/../../north/build/_deps/protobuf-build/"
"/home/xbrother/xtfpdir/gitcommit/new/new2/xboard.v2/pkg/util/log/build"
)

target_link_libraries(${TARGET_NAME} PRIVATE
                            atomic
                            dl
                            libprotobuf.a
                            xlib::utils
                            log_pkg)