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
include(XLib)
include(asio)
include(cinatra)
target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party" 
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../util"
"${CMAKE_CURRENT_LIST_DIR}/../public"
)

target_link_libraries(${TARGET_NAME} PUBLIC 
    platform_pkg
    atomic
    nats_static
    xlib::utils
    cinatra   
    asio    
    public                    
)
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

