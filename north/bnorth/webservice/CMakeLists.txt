
set(TARGET_NAME soap)
add_library(${TARGET_NAME})
add_library(northor::soap ALIAS ${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE
.wsdl_parser.cpp
.soap_template.cpp
.soap_factory.cpp
.soap_client.cpp
.soap_server.cpp
)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(cinatra)
include(asio)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../" #根目录
)

target_link_libraries(${TARGET_NAME} PUBLIC
    xlib::utils
    cinatra
    asio    # cinatra依赖
    stdc++fs# cinatra依赖
)

