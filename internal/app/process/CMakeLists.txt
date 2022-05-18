cmake_minimum_required(VERSION 3.16)

add_compile_options(-fPIC)


set(CMAKE_CXX_STANDARD 17)

set(TARGET_NAME process_app)

add_library(${TARGET_NAME} MODULE)

# include(XLib)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../../")

target_sources(${TARGET_NAME} PRIVATE 
"process_app.cc"
"process_impl.cpp"
"process_plugin_manager.cpp"
"process_plugin_so.cpp"
"process_queue_chan.cpp"
"process_queue_manager.cpp"
)

# target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../../dist/platform")

target_link_libraries(${TARGET_NAME} appmgr 
# xlib::error
# xlib::utils 
# platform_pkg
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")