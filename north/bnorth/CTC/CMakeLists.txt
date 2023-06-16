

set(TARGET_NAME ctc_b_northor)
add_library(${TARGET_NAME} MODULE)

# 屏蔽函数符号
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)

target_sources(${TARGET_NAME} PRIVATE
./CTC.cpp
./CTC_center.cpp
./CTC_server.cpp
./CTC_client.cpp
./CTC_indexer.cpp
./CTC_util.cpp
./CTC_stdconfig_option.cpp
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
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/CTC")
# 调试用
# set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/libs")