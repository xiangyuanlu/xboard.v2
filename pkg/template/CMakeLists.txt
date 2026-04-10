
set(TARGET_NAME xtemplate)
add_library(${TARGET_NAME} STATIC)
add_library(xlib::template ALIAS ${TARGET_NAME})
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../cmake;${CMAKE_MODULE_PATH}")
include(openxlsx)
include(abseil)
target_sources(${TARGET_NAME} PRIVATE

    "load_template.cpp"
    "micro_aes.c"
    "xlsx_decode.cpp"
)
set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_features(${TARGET_NAME} PUBLIC cxx_std_17)
target_include_directories(${TARGET_NAME} PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_include_directories(${TARGET_NAME} PUBLIC ${CMAKE_CURRENT_LIST_DIR}/../..)

target_link_libraries(${TARGET_NAME} PUBLIC
    OpenXLSX::OpenXLSX
    absl::strings
    xlib::utils
)
