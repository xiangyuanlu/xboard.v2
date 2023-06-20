set(TARGET_NAME storage_test)

add_executable(${TARGET_NAME} storage_test.cpp)

target_link_libraries(${TARGET_NAME} PRIVATE
northor::b_interface
)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../common"
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)