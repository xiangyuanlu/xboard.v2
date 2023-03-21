cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)


set(CMAKE_CXX_STANDARD 17)

set(TARGET_NAME tsdb_app)

add_library(${TARGET_NAME} SHARED)

include(sqlite3)
include(leveldb)
include(zstd)

target_compile_definitions(${TARGET_NAME} PUBLIC "CMAKE_INCLUDE_TSDB")


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../")

target_sources(${TARGET_NAME} PRIVATE 
"tsdb_app.cc"
"tsdb_conf_db_helper.cpp"
"tsdb_conf_db_sqlite.cpp"
"tsdb_engine_helper.cpp"
"tsdb_engine_file.cpp"
"tsdb_engine_leveldb.cpp"
)

target_link_libraries(${TARGET_NAME} 
# xlib::error 
xlib::utils 
# platform_pkg
leveldb
sqlite3 libzstd_static appmgr event_app)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")