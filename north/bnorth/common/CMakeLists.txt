add_subdirectory(webservice)

set(TARGET_NAME b_interface)
add_library(${TARGET_NAME})
add_library(northor::b_interface ALIAS ${TARGET_NAME})

target_sources(${TARGET_NAME} PRIVATE
./resource/spot_cache.cpp
./resource/resource_proxy.cpp
./resource/resource_index.cpp
./resource/resource_context.cpp
./resource/resource_mgr.cpp

./src/b_ftp_service.cpp
./src/b_common.cpp
./src/common_util.cpp
./src/b_center.cpp

./alarm/b_alarm_active.cpp
./alarm/b_alarm_history.cpp
./alarm/b_alarm_mgr.cpp
./alarm/b_alarm_data_convert.cpp

./file/b_file_csv.cpp
./file/b_file_xml.cpp
./file/CTC/ctc_file_xml.cpp

./storage/b_storage_absolute.cpp
./storage/b_storage_interval.cpp
./storage/b_storage_precent.cpp
./storage/b_storage_multiple.cpp
./storage/b_storage_mgr.cpp
./storage/b_storage_mgr.cpp
./storage/b_storage_db_sqlite.cpp
./storage/b_storage_db_helper.cpp
./storage/b_storage_data_convert.cpp

./storage/CTC/ctc_storage_absolute.cpp
./storage/CTC/ctc_storage_interval.cpp
./storage/CTC/ctc_storage_precent.cpp
./storage/CTC/ctc_storage_multiple.cpp


./log/b_log.cpp

)

target_compile_definitions(${TARGET_NAME} PUBLIC ASIO_STANDALONE)
target_compile_definitions(${TARGET_NAME} PUBLIC "CMAKE_INCLUDE_NORTH")
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)


include(XLib)
include(rapidcsv)
include(tinyxml2)
include(nlohmann_json)
include(fineftp)
include(sqlite3)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/fineftp-server/fineftp-server/include"
)

target_link_libraries(${TARGET_NAME} PUBLIC
    northor::webservice
    platform_pkg
    rapidcsv
    fineftp::server
    sqlite3
)

