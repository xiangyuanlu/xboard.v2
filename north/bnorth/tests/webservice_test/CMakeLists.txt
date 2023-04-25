set(TARGET_NAME webservice_test)

add_executable(${TARGET_NAME} webservice_test.cpp)

target_link_libraries(${TARGET_NAME} PRIVATE
northor::webservice
)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../../common/webservice"
)

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)