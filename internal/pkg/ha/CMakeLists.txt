set(TARGET_NAME ha_pkg)

add_library(${TARGET_NAME} STATIC)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)

target_include_directories(${TARGET_NAME} PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}/../../.."
    "${CMAKE_CURRENT_LIST_DIR}/../../"
)

include(XLib)
include(asio)
include(cinatra)
include(nlohmann_json)
include(spdlog)

target_sources(${TARGET_NAME} PRIVATE
    "../config/haconf.cc"
    "../role/role_manager.cc"
    "../sync/sync_client.cc"
    "${CMAKE_CURRENT_LIST_DIR}/ha_util.cc"
)

target_link_libraries(${TARGET_NAME} PUBLIC
    xlib::error
    xlib::utils
    nlohmann_json
    asio
    cinatra
    spdlog::spdlog
)
