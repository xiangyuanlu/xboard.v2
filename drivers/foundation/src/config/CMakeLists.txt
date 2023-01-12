

set(TARGET_NAME config)
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../../cmake;${CMAKE_MODULE_PATH}")
add_library(${TARGET_NAME})
add_library(drivers::config ALIAS config)


target_sources(${TARGET_NAME} PRIVATE
"collect_config.cpp"
)

target_compile_features(${TARGET_NAME} PRIVATE cxx_std_17)
target_include_directories(${TARGET_NAME} PUBLIC 
"${CMAKE_CURRENT_LIST_DIR}"
)






