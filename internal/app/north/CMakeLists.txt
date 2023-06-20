cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)

# set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# set(CMAKE_C_VISIBILITY_PRESET hidden)

set(CMAKE_CXX_STANDARD 17)

set(TARGET_NAME north_app)

add_library(${TARGET_NAME} SHARED)

include(sqlite3)
include(nlohmann_json)
# include(XLib)
# include(protobuf)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../")

target_sources(${TARGET_NAME} PRIVATE 
"north_app.cc"
"north_datatransit_impl.cpp"
"north_impl.cpp"
"north_option_db_helper.cpp"
"north_option_db_sqlite.cpp"
"north_plugin_manager.cpp"
"north_plugin_so.cpp"
"north_option_db_file.cpp"
"north_blob_pusher.cpp"
)

target_compile_definitions(${TARGET_NAME} PUBLIC "CMAKE_INCLUDE_NORTH")
target_link_libraries(${TARGET_NAME} 
# xlib::error
# xlib::utils 
# protobuf::libprotobuf 
# platform_pkg
 sqlite3 nlohmann_json appmgr event_app)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")
