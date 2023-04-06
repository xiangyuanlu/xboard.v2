set(TARGET_NAME shared_resource)
add_library(${TARGET_NAME})

add_library(xlib::shared_resource ALIAS shared_resource)
target_sources(${TARGET_NAME} PUBLIC
"shr_center.cpp"
"resource_publisher.cpp"
)

include(XLib)
include(cinatra)
# cinatra需要filesystem库支持，在使用c++ 17但gcc版本为8以下时仅支持experiment::filesystem，需要链接stdc++fs
include(asio)
include(nlohmann_json)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../"#项目根目录
)

target_link_libraries(${TARGET_NAME} PUBLIC
xlib::utils
platform_pkg
nlohmann_json
cinatra
asio    # cinatra依赖
stdc++fs# cinatra依赖
)