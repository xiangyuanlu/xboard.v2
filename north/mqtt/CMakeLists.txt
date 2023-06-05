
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
                            #  ../util/http_client.cpp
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
)
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

