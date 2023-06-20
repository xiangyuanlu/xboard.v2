cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)

# set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# set(CMAKE_C_VISIBILITY_PRESET hidden)

set(CMAKE_CXX_STANDARD 17)

set(TARGET_NAME event_app)

add_library(${TARGET_NAME} SHARED)

include(sqlite3)
include(nlohmann_json)
include(cinatra)
include(openxlsx)
include(asio)
# include(XLib)
# include(protobuf)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../"
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/rapidjson-1.1.0/include"
)

target_sources(${TARGET_NAME} PRIVATE 
"event_app.cc"
"assembly_info.cc"
"./db/event_option_db_helper.cc"
"./db/event_option_db_sqlite.cc"
"./db/rule_option_db_helper.cc"
"./db/rule_option_db_sqlite.cc"
"./processors/compress_process.cc"
"./processors/status_event_process.cc"
"./processors/threshold_event_process.cc"
"./processors/change_event_process.cc"
"./processors/lose_event_process.cc"
"./processors/soe_event_process.cc"
"./processors/fliter_process.cc"
"./spot_manager/spot_manager.cc"
"./spot_manager/shared_resource_manager.cc"
"./output/output_db.cc"
"./output/output_mq.cc"
"./mq/event_queue.cc")

target_compile_definitions(${TARGET_NAME} PUBLIC "CMAKE_INCLUDE_NORTH")
target_link_libraries(${TARGET_NAME} 
# xlib::error
# xlib::utils 
# protobuf::libprotobuf 
# platform_pkg
sqlite3 
nlohmann_json
appmgr
cinatra
OpenXLSX::OpenXLSX
asio
collect_app
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")
