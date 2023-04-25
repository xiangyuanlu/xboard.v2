add_subdirectory(webservice)

set(TARGET_NAME b_interface)
add_library(${TARGET_NAME})
add_library(northor::b_interface ALIAS ${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE
# ./resource/resource_mgr.cpp

./src/b_ftp_service.cpp
./src/b_common.cpp

./alarm/b_alarm_active.cpp
./alarm/b_alarm_history.cpp
./alarm/b_alarm_mgr.cpp

./file/b_file_csv.cpp
./file/b_file_xml.cpp

./storage/b_storage_absolute.cpp
./storage/b_storage_interval.cpp
./storage/b_storage_precent.cpp
./storage/b_storage_mgr.cpp
./storage/b_storage_mgr.cpp

./log/b_log.cpp

)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(XLib)
include(openxlsx)
include(tinyxml2)
include(nlohmann_json)
include(fineftp)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/fineftp-server/fineftp-server/include"
)

target_link_libraries(${TARGET_NAME} PUBLIC
    northor::webservice
    platform_pkg
    nlohmann_json
    OpenXLSX::OpenXLSX
    fineftp::server
)

