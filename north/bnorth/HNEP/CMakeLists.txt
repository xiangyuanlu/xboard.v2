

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
./HNEP_indexer.cpp
./HNEP_util.cpp
./HNEP_stdconfig_option.cpp
./failed_alarm_recorder.cpp
./container/t_semaphore_container.cpp
./container/control_spot_container.cpp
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

# 打包用
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/HNEP/libs")
# 调试用
# set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")