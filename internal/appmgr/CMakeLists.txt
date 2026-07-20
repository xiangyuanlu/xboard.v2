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

# 不使用armv5的编译器编译时，公共资源(来自xweb)无效，链接shared_resource只是为了能编译通过
target_link_libraries(${TARGET_NAME} PUBLIC
  ha_pkg
  xlib::shared_resource
  xlib::error
)


set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")
