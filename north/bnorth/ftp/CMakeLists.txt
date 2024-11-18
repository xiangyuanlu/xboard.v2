cmake_minimum_required(VERSION 3.16)
project(ftp_server)
set(CMAKE_CXX_STANDARD 17)
set(TARGET_NAME ftpserver)
set(source b_ftp_service.cpp)
# set(CMAKE_BUILD_TYPE "Debug")
add_executable(${TARGET_NAME} ${source})


# set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake;${CMAKE_MODULE_PATH}")
include(fineftp)
include(nlohmann_json)

target_link_libraries(${TARGET_NAME} 
fineftp::server
nlohmann_json
# xlib::utils
)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../../" #根目录
"${CMAKE_CURRENT_LIST_DIR}/../../../third_party/fineftp-server/fineftp-server/include"
)

# set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

# set(EXECUTABLE_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/bin")
set(EXECUTABLE_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../dist/package/CTCC/libs")

