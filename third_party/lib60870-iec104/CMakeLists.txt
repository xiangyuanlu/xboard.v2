cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec104)

add_library(${TARGET_NAME} STATIC)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE
        "src/104asdu.cpp"
        "src/104frame.cpp"
        "src/104informationObject.cpp"
       )