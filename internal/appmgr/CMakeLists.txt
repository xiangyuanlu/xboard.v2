set(TARGET_NAME appmgr)

add_library(${TARGET_NAME} SHARED)

include(XLib)

target_include_directories(${TARGET_NAME} PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/../../")

target_sources(${TARGET_NAME} PRIVATE
"app_manager.cc"
"app_plugin_manager.cpp"
"app_plugin_so.cpp"
)


target_link_libraries(${TARGET_NAME} PUBLIC
xlib::shared_resource
xlib::error
# xlib::utils
# platform_pkg
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

