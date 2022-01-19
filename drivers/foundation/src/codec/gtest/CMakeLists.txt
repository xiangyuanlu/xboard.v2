cmake_minimum_required(VERSION 3.0.0)
project(parseTest VERSION 0.1.0)

include(CTest)
enable_testing()

add_executable(parseTest testdemo.cpp codecmanger.cc codec.cc )
target_compile_features(parseTest PRIVATE cxx_std_17)
target_link_libraries(parseTest gtest pthread)
set(CPACK_PROJECT_NAME ${PROJECT_NAME})
set(CPACK_PROJECT_VERSION ${PROJECT_VERSION})
include(CPack)
