cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)

# set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# set(CMAKE_C_VISIBILITY_PRESET hidden)

set(CMAKE_CXX_STANDARD 17)

set(TARGET_NAME strategy_app)

add_library(${TARGET_NAME} SHARED)

include(sqlite3)
include(XLib)
# include(protobuf)

target_compile_definitions(${TARGET_NAME} PUBLIC "CMAKE_INCLUDE_STRA")

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../")

target_sources(${TARGET_NAME} PRIVATE 
"strategy_app.cc"
"strategy_info_db_helper.cpp"
"strategy_info_db_sqlite.cpp"
"strategy_interprete_C02.cpp"
"strategy_interprete_helper.cpp"
"strategy_schedule_helper.cpp"
"strategy_schedule_simple.cpp"
"strategy_spot_cache.cpp"
)

target_link_libraries(${TARGET_NAME} 
# xlib::error 
# protobuf::libprotobuf
# xlib::utils 
# platform_pkg 
# xlib::shared_resource
sqlite3 appmgr)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")