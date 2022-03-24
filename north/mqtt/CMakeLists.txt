
set(TARGET_NAME mqtt_northor)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
                             ./mqtt_client.cpp 
                             ./mqtt_client_mgr.cpp 
                             ./mqtt_center.cpp
                             ./interface.cpp
                             ../util/north_util.cpp
                             ../util/shell_util.cc
                             ../util/os_file.cpp
                             ../util/mem_map_file.cpp
                             ../util/file_util.cc
                             ../util/xshm.cc
                             ../util/shm_implement.cc
                             ../util/http_client.cpp
                             ../../internal/pkg/proto/north/north.pb.cc
                             ../../internal/pkg/proto/common/common.pb.cc
                             ../../internal/pkg/util/valuetrans.cpp
                             ../util/system.cpp
                             
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(mosquitto)
include(handy)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party" 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/third_party/protobuf/src"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/mosquitto-2.0.14/include/"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/spdlog/include"
)

target_link_directories(${TARGET_NAME} PRIVATE 
"${CMAKE_CURRENT_LIST_DIR}/../../north/build/_deps/protobuf-build/"
"${CMAKE_CURRENT_LIST_DIR}/../../north/build/_deps/mosquitto-build/lib/"
"${CMAKE_CURRENT_LIST_DIR}/../../north/build/_deps/handy-build/"
"${CMAKE_CURRENT_LIST_DIR}/../../pkg/util/log"
)

target_link_libraries(${TARGET_NAME} PRIVATE
                            atomic
                            mosquitto_static
                            #xlib::utils
                            #xlib::drvinf
                            libprotobuf.a
                            libhandy_s.a
                            log_pkg
)

