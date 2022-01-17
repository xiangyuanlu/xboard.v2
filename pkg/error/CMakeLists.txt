
set(TARGET_NAME xerror)
add_library(${TARGET_NAME} STATIC)
target_sources(${TARGET_NAME} PRIVATE 

"error_code.cpp"
)

target_include_directories(${TARGET_NAME} PUBLIC ${CMAKE_CURRENT_LIST_DIR})