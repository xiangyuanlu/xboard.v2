cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec61850_driver)

set(CMAKE_CXX_VISIBILITY_PRESET default)

set(CMAKE_C_VISIBILITY_PRESET default)

add_library(${TARGET_NAME} MODULE)

include(libiec61850)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

#include_directories(${CMAKE_CURRENT_LIST_DIR}/../../../third_party/libiec61850-1.5 )
#include_directories(protocol)
#link_directories(iec61850/lib)

target_sources(${TARGET_NAME} PRIVATE
        "iec61850.cpp"
        "iec61850_board.cpp"
        "iec61850_agent.cpp"
        "iec61850_blob_manager.cpp"
        "iec61850_command_builder.cpp"
        #"iec61850_board_builder.cpp"
        "iec61850_board_manager.cpp"
        "iec61850_thread_scheduler.cpp"
        "protocol/iec61850_command.cpp"
        "protocol/iec61850basebusiness.cpp"
        "protocol/iec61850connection.cpp"
        "protocol/iec61850singleconnection.cpp"
        "protocol/iec61850model.cpp"
        "protocol/iec61850report.cpp"
        "protocol/iec61850reportpool.cpp"
        "protocol/iec61850filecontrollor.cpp"
        "protocol/iec61850controllor.cpp"
        "protocol/tarball.cpp"
        "protocol/iec61850writecontrollor.cpp"
        "protocol/iec61850reader.cpp"
       )

#add_subdirectory(test)

target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5" 
)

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
