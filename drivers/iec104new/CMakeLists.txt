cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec104new_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/104asdu.cpp"
        "protocol/104frame.cpp"
        "protocol/104connection.cpp"
        "protocol/safe_socket.cpp"
        "protocol/104informationObject.cpp"
        "protocol/104manager.cpp"
        "iec104_command_builder.cpp"
        "iec104_command_log.cpp"
        "iec104_board_manager.cpp"
        "iec104_spotParser.cpp"
        "iec104_board.cpp"
        "iec104_agent.cpp"
        "iec104.cpp"
       )

# add_subdirectory(test)
include(XLib)
include(61850)

target_include_directories(${TARGET_NAME} PRIVATE
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5/"
"${CMAKE_CURRENT_LIST_DIR}/")

target_link_libraries(${TARGET_NAME} PRIVATE
       drivers::foundation
       xlib::utils
       xlib::transfer
       hal-shared
       iec61850
       pthread
)
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/plugins")
