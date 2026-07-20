cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)

set(CMAKE_CXX_STANDARD 17)

set(TARGET_NAME collect_app)

add_library(${TARGET_NAME} SHARED)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../")

target_sources(${TARGET_NAME} PRIVATE 
"agent_impl.cc"
"agent_plugin_manager.cc"
"agent_plugin_so.cc"
"collect_app.cc"
"metrics.cpp"
"south_datatransit_impl.cpp"
# "testClass.cpp"
)

# target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../../dist/platform")

include(XLib)
include(nlohmann_json)
include(prometheus)

target_link_libraries(${TARGET_NAME} PUBLIC
xlib::cmdbapi 
appmgr
ha_pkg
nlohmann_json
prometheus-cpp::core
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")
