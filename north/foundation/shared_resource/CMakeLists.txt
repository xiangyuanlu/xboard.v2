set(TARGET_NAME shared_resource)
add_library(${TARGET_NAME})

add_library(north::shared_resource ALIAS shared_resource)
target_sources(${TARGET_NAME} PUBLIC
"shared_resource_manager.cpp"
)

include(XLib)
include(cinatra)
include(asio)
include(nlohmann_json)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../util"
"${CMAKE_CURRENT_LIST_DIR}/../../../"#项目根目录
)

target_link_libraries(${TARGET_NAME} PUBLIC
xlib::utils
nlohmann_json
cinatra
asio
)