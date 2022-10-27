cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME modbus_driver)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

set(CMAKE_C_VISIBILITY_PRESET hidden)
add_library(${TARGET_NAME} MODULE)
target_sources(${TARGET_NAME} PRIVATE 
"modbus.cpp"
"modbus_command_builder.cpp"
"protocol/modbus_packet.cpp"
"protocol/modbus_command.cpp"
)



target_link_libraries(${TARGET_NAME} PRIVATE 

drivers::foundation
xlib::utils
pthread
)
