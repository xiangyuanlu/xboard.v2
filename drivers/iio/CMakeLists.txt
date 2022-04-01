cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iio_driver)

add_library(${TARGET_NAME} MODULE)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "iio_agent_builder.cpp"
        "iio_agent.cpp"
        "iio_command_builder.cpp"
        "iio.cpp"
        "protocol/iio_packet.cpp"
        "protocol/iio_command.cpp"
        "protocol/io_utils.cpp"
        "iio_command_executor.cpp"
       )

add_subdirectory(test)

target_link_libraries(${TARGET_NAME} PRIVATE 
       drivers::foundation
       xlib::utils
       pthread
)
