cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME modbus)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
"modbus_agent_builder.cpp"
"modbus_agent.cpp"
"modbus_spots_commands_builder.cpp"
"modbus.cpp"
)



target_link_libraries(${TARGET_NAME} PRIVATE 

foundation
)









