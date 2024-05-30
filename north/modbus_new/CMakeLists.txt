
set(TARGET_NAME modbusTCP_northor)
add_library(${TARGET_NAME} MODULE)

# 屏蔽函数符号
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_C_VISIBILITY_PRESET hidden)

target_sources(${TARGET_NAME} PRIVATE
./modbusdef/modbus_define.cpp
./modbus_file.cpp
./modbus_file_manager.cpp
./reg_manager.cpp
./modbus_service.cpp
./modbus_center.cpp
./interface.cpp
./modbus/src/modbus-tcp.c
./modbus/src/modbus-data.c
./modbus/src/modbus.c
)
target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(openxlsx)
include(libxlsxwriter)
include(asio)
include(XLib)
include(nlohmann_json)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/robin-hood-hashing/src/include"
)

target_link_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../dist/libs"
)

target_link_libraries(${TARGET_NAME} PRIVATE
    platform_pkg
    xlib::utils
    nlohmann_json
    OpenXLSX::OpenXLSX
    xlsxwriter
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/package/modbus")
# set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

