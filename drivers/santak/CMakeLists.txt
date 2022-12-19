cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME santak_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/santak_command.cpp"
        "protocol/santak_packet.cpp"
        "santak_agent.cpp"
        "santak_agent_builder.cpp"
        "santak_command_builder.cpp"
        "santak.cpp"
       )

add_subdirectory(test)

target_link_libraries(${TARGET_NAME} PRIVATE 
       drivers::foundation
       xlib::utils
       pthread
)
