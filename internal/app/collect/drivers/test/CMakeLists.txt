cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME testDriver)
project(testDriver)
add_executable(${TARGET_NAME})


target_sources(${TARGET_NAME} PRIVATE test.cpp)

target_include_directories(
        ${TARGET_NAME}
        PUBLIC
        "../../../../../pkg/")


target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)


target_link_libraries(${TARGET_NAME} PRIVATE  pthread dl)