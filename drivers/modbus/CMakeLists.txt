cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME modbus_driver)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
"modbus.cpp"
"modbus_command_builder.cpp"
# "modbus_agent_builder.cpp"
# "modbus_agent.cpp"
"protocol/modbus_packet.cpp"
"protocol/modbus_command.cpp"
)


add_subdirectory(test)


target_link_libraries(${TARGET_NAME} PRIVATE 

drivers::foundation
xlib::utils
pthread
)
