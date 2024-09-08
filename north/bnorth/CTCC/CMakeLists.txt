

set(TARGET_NAME ctcc_b_northor)
add_library(${TARGET_NAME} MODULE)

# 屏蔽函数符号
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)

target_sources(${TARGET_NAME} PRIVATE
./CTCC.cpp
./CTCC_center.cpp
./CTCC_server.cpp
./CTCC_client_center.cpp
./CTCC_client.cpp
./CTCC_api_helper.cpp
./CTCC_context.cpp
./CTCC_message.cpp
./CTCC_util.cpp
./CTCC_rule_dispatch.cpp
./ctcc_resource/CTCC_resource_mgr.cpp
./ctcc_resource/CTCC_resource_indexer.cpp
./ctcc_resource/CTCC_container.cpp
./ctcc_resource/CTCC_stdconfig_option.cpp
./ctcc_storage/ctcc_storage_absolute.cpp
./ctcc_storage/ctcc_storage_interval.cpp
./ctcc_storage/ctcc_storage_precent.cpp
./ctcc_storage/ctcc_storage_multiple.cpp
./ctcc_storage/ctcc_storage_mgr.cpp
./ctcc_file/ctcc_file_xml.cpp

./ctcc_smartdoor/ctcc_dac_convert.cpp
./ctcc_smartdoor/ctcc_dac_id_map.cpp
./ctcc_smartdoor/ctcc_card_mgr.cpp
./ctcc_smartdoor/ctcc_dac_mgr.cpp

../common/smartdoor/dac_mgr.cpp
../common/smartdoor/http/http_dac.cpp
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(${TARGET_NAME} PRIVATE
    northor::b_interface
)

target_include_directories(${TARGET_NAME} PRIVATE
"${CMAKE_CURRENT_LIST_DIR}" #当前目录
"${CMAKE_CURRENT_LIST_DIR}/../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../common" #B接口公共部分目录
)

include(TargetArch)
target_architecture(output_var)
if(output_var MATCHES "armv5")
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/CTCC/libs")
else()
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")
endif()

# 打包用
# set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/CTCC/libs")
# 调试用
#set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")