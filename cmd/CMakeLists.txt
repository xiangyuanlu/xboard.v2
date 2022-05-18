set(TARGET_NAME xboard.v2)

add_compile_options(-fPIC)
set(CMAKE_CXX_STANDARD 17)


add_executable(${TARGET_NAME} xboard/main.cpp)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
# include(XLib)

target_include_directories(${TARGET_NAME} PUBLIC
        "./"
        "../")

target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../dist/platform")

target_link_libraries(${TARGET_NAME} PRIVATE 
# xlib::error
# xlib::utils 
# platform_pkg
appmgr c z pthread dl)


set(EXECUTABLE_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../dist/bin")
