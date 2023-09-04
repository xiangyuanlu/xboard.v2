cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME http_driver)
include(cinatra)
include(asio)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE 
"http.cpp"
"http_command_builder.cpp"
"http_command_executor.cpp"
"protocol/http_packet.cpp"
"protocol/http_command.cpp"
"http_dac_handler.cpp"
"dac_spot_parser.cpp"
)


add_subdirectory(test)


target_link_libraries(${TARGET_NAME} PRIVATE 

drivers::foundation
cinatra
asio
xlib::utils
pthread
)
