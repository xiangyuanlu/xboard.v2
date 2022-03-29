set(TARGET_NAME nats_northor)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
                             ./nats_client.cpp 
                             ./nats_client_mgr.cpp 
                             ./nats_center.cpp
                             ./interface.cpp
                             ../util/north_util.cpp
                             ../../internal/pkg/util/valuetrans.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(nats)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party" 
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/third_party/protobuf/src"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/spdlog/include"
)

target_link_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../pkg/util/log"
"${CMAKE_CURRENT_LIST_DIR}/../../internal/pkg/proto/common"
"${CMAKE_CURRENT_LIST_DIR}/../../internal/pkg/proto/north"
)

target_link_libraries(${TARGET_NAME} PUBLIC 
                            atomic
                            nats_static
                            log_pkg
                            north_proto_internal_pkg
                            common_proto_internal_pkg
                                  
)

