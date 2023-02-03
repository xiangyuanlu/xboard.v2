cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME localos_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/CommonConvert.cpp"
        "protocol/localosboard.cpp"
        "protocol/localos_command.cpp"
        "localos_agent.cpp"
        "localos_command_builder.cpp"
        "localos.cpp"
       )

add_subdirectory(test)

target_link_libraries(${TARGET_NAME} PRIVATE 
       drivers::foundation
       xlib::utils
       pthread
)