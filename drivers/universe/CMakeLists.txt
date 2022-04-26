cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME universe_driver)
include(lua5)
include(sol2)
add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
"universe.cpp"
"universe_command_builder.cpp"
"universe_agent_builder.cpp"
"universe_agent.cpp"
"universe_command_executor.cpp"
"protocol/universe_flow.cpp"
"protocol/universe_command.cpp"
"protocol/universe_packet.cpp"
)


add_subdirectory(test)


target_link_libraries(${TARGET_NAME} PRIVATE 

drivers::foundation
drivers::interp
xlib::utils
pthread
lua-lib 
sol2::sol2
)
