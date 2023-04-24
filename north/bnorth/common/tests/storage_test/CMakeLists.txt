set(TARGET_NAME storage_test)

add_executable(${TARGET_NAME} storage_test.cpp)

target_link_libraries(${TARGET_NAME} PRIVATE
northor::b_interface
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)