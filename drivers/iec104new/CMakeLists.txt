cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec104new_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/104asdu.cpp"
        "protocol/104frame.cpp"
        "protocol/104connection.cpp"
        "protocol/safeSocket.cpp"
        "protocol/104informationObject.cpp"
        "protocol/104manager.cpp"
        "iec104commandBuilder.cpp"
        "iec104boardManager.cpp"
        "iec104spotParser.cpp"
        "iec104board.cpp"
        "iec104agent.cpp"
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
       iec61850
       iec61850-shared
       pthread
)
set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/plugins")
