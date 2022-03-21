
set(TARGET_NAME nats_northor)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
                             ./nats_client.cpp 
                             ./nats_client_mgr.cpp 
                             ./nats_center.cpp
                             ./interface.cpp
                             ../util/north_util.cpp
                             ../../internal/pkg/proto/north/north.pb.cc
                             ../../internal/pkg/proto/common/common.pb.cc
                             ../../internal/pkg/util/valuetrans.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(nats)
target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party" 
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/third_party/protobuf/src"
"${CMAKE_CURRENT_LIST_DIR}/../util"
)

target_link_directories(${TARGET_NAME} PRIVATE 
"${CMAKE_CURRENT_LIST_DIR}/../../north/build/_deps/protobuf-build/"
)

target_link_libraries(${TARGET_NAME} PRIVATE 
                            nats_static
                            xlib::utils
                            xlib::drvinf
                            libprotobuf.a
                                  
)

