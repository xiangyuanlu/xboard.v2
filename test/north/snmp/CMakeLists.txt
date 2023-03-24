set(CMAKE_CXX_FLAGS -pthread)
set(TARGET_NAME snmp_test)
add_executable(${TARGET_NAME} snmp_test.cpp)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}/../../../north/snmp"
)

target_link_libraries(${TARGET_NAME} PRIVATE
snmp_northor
)