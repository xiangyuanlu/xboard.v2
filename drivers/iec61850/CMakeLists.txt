cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec61850_driver)

set(CMAKE_CXX_VISIBILITY_PRESET default)

set(CMAKE_C_VISIBILITY_PRESET default)

add_library(${TARGET_NAME} MODULE)

include(iec61850)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

include_directories(iec61850/include)
link_directories(iec61850/lib)

target_sources(${TARGET_NAME} PRIVATE
        "iec61850.cpp"
        "protocol/iec61850_command.cpp"
        "iec61850_board.cpp"
        "iec61850_agent.cpp"
        "iec61850_agent_builder.cpp"
        "iec61850_command_builder.cpp"
        "iec61850_board_builder.cpp"
        "iec61850/iec61850connection.cpp"
        "iec61850/iec61850model.cpp"
        "iec61850/iec61850report.cpp"
        "iec61850/iec61850reportpool.cpp"
        "iec61850/iec61850filecontrollor.cpp"
        "iec61850/iec61850controllor.cpp"
        "iec61850/tarball.cpp"
       )

add_subdirectory(test)


target_link_libraries(${TARGET_NAME} PUBLIC 
       drivers::foundation
       xlib::utils
       pthread
       xlib::transfer
       fmt::fmt
       iec61850
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/plugins")
#target_link_libraries(${TARGET_NAME} /home/xbrother/xboard.v2/drivers/iec61850/iec61850/lib/libiec61850.a)
