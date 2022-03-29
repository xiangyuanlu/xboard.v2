project(codecD)
set(TARGET_NAME codec)
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../../../cmake;${CMAKE_MODULE_PATH}")
include(abseil)
include(spdlog)
include(gtest)
add_executable(${TARGET_NAME})
target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)

target_sources(${TARGET_NAME} PRIVATE  
"../codec_manager.cc"
"testdemo.cpp"
"../../util/util.cpp"
)


target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../util/"
"${CMAKE_CURRENT_LIST_DIR}/../"
)

target_link_libraries(${TARGET_NAME} PUBLIC  

absl::strings
spdlog
gtest
)