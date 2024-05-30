

set(TARGET_NAME hnep_b_northor)
add_library(${TARGET_NAME} MODULE)


# 屏蔽函数符号
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)

target_sources(${TARGET_NAME} PRIVATE
./HNEP.cpp
./HNEP_center.cpp
./HNEP_server.cpp
./HNEP_client_center.cpp
./HNEP_client.cpp
./HNEP_api_helper.cpp
./HNEP_context.cpp
./HNEP_message.cpp
./HNEP_util.cpp
./HNEP_rule_dispatch.cpp
./HNEP_api_helper.cpp
./hnep_file/hnep_file_csv.cpp
./hnep_resource/HNEP_container.cpp
./hnep_resource/HNEP_resource_mgr.cpp
./hnep_resource/HNEP_resource_indexer.cpp
./hnep_storage/hnep_storage_absolute.cpp
./hnep_storage/hnep_storage_interval.cpp
./hnep_storage/hnep_storage_precent.cpp
./hnep_storage/hnep_storage_multiple.cpp
./hnep_storage/hnep_storage_mgr.cpp
./hnep_storage/hnep_storage_data_convert.cpp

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
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/HNEP/libs")
else()
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")
endif()

# 打包用
#  set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/HNEP/libs")
# 调试用
#set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")