set(TARGET_NAME transfer)
add_library(${TARGET_NAME} STATIC)
add_library(xlib::transfer ALIAS transfer)

include(handy)

target_sources(${TARGET_NAME} PRIVATE

"base/transfer.cc"
"serial/com_transfer.cpp"
"serial/WzSerialPort.cpp"
"tcp/tcp_transfer.cc"
"tcp/tcp_server_transfer.cc"
"udp/udp_transfer.cc"
"udp/udp_server_transfer.cc"
"udp/lua_udp_server_transfer.cc"
"udp/udp_common_server_transfer.cc"
"virtual/virtual_transfer.cc"
)


target_include_directories(${TARGET_NAME} PUBLIC

"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../../"
)


target_compile_definitions(${TARGET_NAME} PUBLIC
"CAKE_INCLUDE_IOTRANSFER"
"CAKE_INCLUDE_BOARD_INFO"
)

target_link_libraries(${TARGET_NAME} PRIVATE

handy_s
xlib::utils

)

add_executable(lua_udp_server_transfer_test EXCLUDE_FROM_ALL
  "udp/lua_udp_server_transfer_test.cc"
)

target_link_libraries(lua_udp_server_transfer_test PRIVATE
  transfer
  pthread
  atomic
)

add_executable(wz_serial_port_close_test EXCLUDE_FROM_ALL
  "serial/wz_serial_port_close_test.cc"
  "serial/WzSerialPort.cpp"
)

target_compile_definitions(wz_serial_port_close_test PRIVATE
  "CAKE_INCLUDE_IOTRANSFER"
)

target_include_directories(wz_serial_port_close_test PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/serial/test_stubs"
  "${CMAKE_CURRENT_LIST_DIR}/serial"
)
