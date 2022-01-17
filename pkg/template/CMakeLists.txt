
set(TARGET_NAME xtemplate)
add_library(${TARGET_NAME} STATIC)


target_sources(${TARGET_NAME} PRIVATE 

"load_template.cpp")
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)
target_include_directories(${TARGET_NAME} PUBLIC ${CMAKE_CURRENT_LIST_DIR})

