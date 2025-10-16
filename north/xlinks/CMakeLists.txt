
set(TARGET_NAME xlinks_northor)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
                            ./xlinks_client.cpp 
                            ./xlinks_client_mgr.cpp 
                            ./xlinks_center.cpp
                            ./xlinks_auth.cpp
                            ./xlinks_topic.cpp
                            ./xlinks_device_mapper.cpp
                            ./interface.cpp
                            ../util/north_util.cpp
                            ../util/shell_util.cc
                            ../util/os_file.cpp
                            ../util/mem_map_file.cpp
                            ../util/file_util.cc
                            ../util/xshm.cc
                            ../util/shm_implement.cc
                            ../../internal/pkg/util/valuetrans.cpp
                            ../util/system.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(mosquitto)
include(XLib)
include(asio)
include(cinatra)
include(nlohmann_json)

target_link_libraries(${TARGET_NAME} PRIVATE
    platform_pkg
    atomic
    libmosquitto_static
    asio
    cinatra
    xlib::utils
    common
    nlohmann_json
    ssl
    crypto
)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/mosquitto-2.0.14/include"
)
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/package/xlinks")

