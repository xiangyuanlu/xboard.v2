cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec104_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/iec104_command.cpp"
        "iec104/CommonConvert.cpp"
        "iec104/iec104model.cpp"
        "iec104/iec104board.cpp"
        "iec104_agent.cpp"
        "iec104_command_builder.cpp"
        "iec104.cpp"
       )

add_subdirectory(test)

target_link_libraries(${TARGET_NAME} PRIVATE 
       drivers::foundation
       xlib::utils
       pthread
)
