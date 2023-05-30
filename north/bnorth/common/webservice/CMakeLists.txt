
set(TARGET_NAME webservice)
add_library(${TARGET_NAME})
add_library(northor::webservice ALIAS ${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE
./soap_client_factory.cpp
./soap_client.cpp
./soap_server.cpp
./soap_router.cpp
./soap_converter.cpp
./soap_template_mgr.cpp
./soap_template.cpp
./soap_message.cpp
./soap_util.cpp
./wsdl/template_builder.cpp
./wsdl/wsdl_helper.cpp
./wsdl/delegate_namespace.cpp
)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(cinatra)
include(nlohmann_json)
include(asio)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}" #当前目录
)

target_link_libraries(${TARGET_NAME} PUBLIC
    xlib::utils
    nlohmann_json
    cinatra
    asio    # cinatra依赖
    stdc++fs# cinatra依赖
)

