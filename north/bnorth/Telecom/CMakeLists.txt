

set(TARGET_NAME b_northor)
add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE
./HunanEP.h
./HunanEP_handler.cpp
./HunanEP_client.cpp
./HunanEP_client_mgr.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(tinyxml2)
include(nlohmann_json)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../foundation"
)

target_link_libraries(${TARGET_NAME} PRIVATE
    northor::b_interface
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/bnorth")