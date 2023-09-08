cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME virtual_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "protocol/virtual_command.cpp"
        "virtual_command_builder.cpp"
        "virtual_command_executor.cpp"
        "virtual.cpp"
       )

add_subdirectory(test)

target_include_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../../")
target_link_libraries(${TARGET_NAME} PRIVATE 
       drivers::foundation
       xlib::utils
       pthread
)
