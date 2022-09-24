
set(CMAKE_CXX_FLAGS -pthread)
set(TARGET_NAME foundation_test)
add_executable(${TARGET_NAME} foundation_test.cpp)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../../north/foundation"
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/rapidjson-1.1.0/include"
)

target_link_libraries(${TARGET_NAME} PRIVATE
north::shared_resource
)