
set(TARGET_NAME b_interface)
add_library(${TARGET_NAME})
add_library(northor::b_interface ALIAS ${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE
./resource_mgr.cpp
./b_ftp_service.cpp
./b_wsdl_parser.cpp
./b_soap.cpp
./b_handler.cpp
./b_server.cpp
./b_client.cpp
./b_client_mgr.cpp
./b_center.cpp
./b_common.cpp

../alarm/b_alarm_active.cpp
../alarm/b_alarm_history.cpp
../alarm/b_alarm_mgr.cpp

../file/b_file_csv.cpp
../file/b_file_xml.cpp

../storage/b_storage_absolute.cpp
../storage/b_storage_interval.cpp
../storage/b_storage_precent.cpp
../storage/b_storage_mgr.cpp
../storage/b_storage_mgr.cpp

../log/b_log.cpp

)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(openxlsx)
include(tinyxml2)
include(cinatra)
include(asio)
include(nlohmann_json)
include(fineftp)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/fineftp-server/fineftp-server/include"
)

target_link_libraries(${TARGET_NAME} PUBLIC
    platform_pkg
    xlib::utils
    nlohmann_json
    OpenXLSX::OpenXLSX
    tinyxml2::tinyxml2
    fineftp::server
    cinatra
    asio    # cinatra依赖
    stdc++fs# cinatra依赖
)

