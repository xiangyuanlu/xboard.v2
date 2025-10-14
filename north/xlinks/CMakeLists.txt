cmake_minimum_required(VERSION 3.10)

project(xlinks_north VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找依赖库
find_package(mosquitto REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(Protobuf REQUIRED)
find_package(absl REQUIRED)

# 包含目录
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/internal
    ${CMAKE_SOURCE_DIR}/pkg
    ${CMAKE_SOURCE_DIR}/north
)

# 源文件
set(SOURCES
    xlinks_client.cpp
    xlinks_client_mgr.cpp
    xlinks_center.cpp
    interface.cpp
)

# 头文件
set(HEADERS
    xlinks_types.h
    xlinks_client.h
    xlinks_client_mgr.h
    xlinks_center.h
)

# 创建动态库
add_library(${PROJECT_NAME} SHARED ${SOURCES} ${HEADERS})

# 链接库
target_link_libraries(${PROJECT_NAME}
    PRIVATE
        mosquitto
        nlohmann_json::nlohmann_json
        protobuf::libprotobuf
        absl::strings
        pthread
        dl
)

# 设置输出目录
set_target_properties(${PROJECT_NAME} PROPERTIES
    OUTPUT_NAME "xlinks_north"
    PREFIX "lib"
    SUFFIX ".so"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/north"
)

# 安装规则
install(TARGETS ${PROJECT_NAME}
    LIBRARY DESTINATION /xbrother/north/xlinks
)

install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/configs/mainfest.json
    ${CMAKE_CURRENT_SOURCE_DIR}/configs/uiSchema.json
    DESTINATION /xbrother/north/xlinks
)

install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/configs/config.json
    DESTINATION /xbrother/north/xlinks/configs
)

# 编译选项
target_compile_options(${PROJECT_NAME} PRIVATE
    -Wall
    -Wextra
    -Werror
    -fPIC
)

# 打印信息
message(STATUS "Configuring xlinks north plugin")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  CXX Compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "  CXX Standard: ${CMAKE_CXX_STANDARD}")

