cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME snmp_driver)

set(CMAKE_CXX_VISIBILITY_PRESET default)

set(CMAKE_C_VISIBILITY_PRESET default)

include(snmp++)
include(fmt)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/snmp_command.cpp"
        "protocol/snmp_packet.cpp"
        "snmp_agent.cpp"
        "snmp_command_builder.cpp"
        "snmp_command_executor.cpp"
        "snmpv3_command_executor.cpp"
        "snmp.cpp"
       )

add_subdirectory(test)

target_link_libraries(${TARGET_NAME} PUBLIC 
       drivers::foundation
       xlib::utils
       pthread

       snmp++_static
       xlib::transfer
       fmt::fmt
)
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/plugins")