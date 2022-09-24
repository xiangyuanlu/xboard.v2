set(TARGET_NAME shared_resource)
add_library(${TARGET_NAME})

add_library(north::shared_resource ALIAS shared_resource)
target_sources(${TARGET_NAME} PRIVATE
"shared_resource_manager.cpp"
)

include(XLib)
include(cinatra)
include(asio)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../util"
"${CMAKE_CURRENT_LIST_DIR}/../../../"#项目根目录
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/rapidjson-1.1.0/include"#rapidjson库，只需引入头文件
)

target_link_libraries(${TARGET_NAME} PRIVATE
xlib::utils
cinatra
asio
)