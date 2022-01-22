
set(TARGET_NAME xerror)
add_library(${TARGET_NAME} STATIC)
add_library(xlib::error ALIAS ${TARGET_NAME})
target_sources(${TARGET_NAME} PRIVATE 

"error_code.cpp"
)


target_compile_definitions(${TARGET_NAME} PUBLIC "CAKE_INCLUDE_ERROR_CODE")
target_include_directories(${TARGET_NAME} PUBLIC ${CMAKE_CURRENT_LIST_DIR})