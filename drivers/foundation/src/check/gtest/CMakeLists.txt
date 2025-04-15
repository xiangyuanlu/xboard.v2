cmake_minimum_required(VERSION 3.0.0)
project(parseTest VERSION 0.1.0)





set(TARGET_NAME check)
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../../../cmake;${CMAKE_MODULE_PATH}")
include(spdlog)
add_executable(${TARGET_NAME})
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

target_sources(check PRIVATE  
"../check.cc"
"testdemo.cpp"
)



target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
)

target_link_libraries(${TARGET_NAME} PUBLIC  
drivers::util
spdlog
)