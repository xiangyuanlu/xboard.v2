set(TARGET_NAME api_app)

# set(CMAKE_CXX_VISIBILITY_PRESET hidden)

# set(CMAKE_C_VISIBILITY_PRESET hidden)

add_library(${TARGET_NAME} MODULE)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)

# include(asio)
# include(cinatra)

include(handy)
# include(XLib)
# include(protobuf)

target_sources(${TARGET_NAME} PRIVATE
"api_app.cc"
"${CMAKE_CURRENT_LIST_DIR}/../../../pkg/util/net/url/url.cpp"
)


target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../../")

target_link_libraries(${TARGET_NAME}  PRIVATE
    handy_s
# asio
# cinatra
# -lstdc++fs
    appmgr
    collect_app
    north_app
    strategy_app
    tsdb_app
    # xlib::shared_resource
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")
