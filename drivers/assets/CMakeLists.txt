cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME asset_driver)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
"assets.cpp"
"assets_command_builder.cpp"
"assets_agent_builder.cpp"
"assets_agent.cpp"
"protocol/assets_packet.cpp"
"protocol/assets_command.cpp"
)


add_subdirectory(test)


target_link_libraries(${TARGET_NAME} PRIVATE 

drivers::foundation
xlib::utils
pthread
)
