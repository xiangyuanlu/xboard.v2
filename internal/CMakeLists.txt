cmake_minimum_required(VERSION 3.16)

project(internal_p)

set(CMAKE_CXX_STANDARD 17)

add_compile_options(-fPIC)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")
add_definitions(-DPUSHDIRECT)

# 添加处理器架构弘定义，用于精简不需要在每个平台上都运行的模块
include(TargetArch)
target_architecture(compile_arch)
if(compile_arch MATCHES "armv5")
  add_definitions(-D ARCH_ARMV5)
elseif(compile_arch MATCHES "x86_64")
  add_definitions(-D ARCH_X86_64)
elseif(compile_arch MATCHES "armv7")
  add_definitions(-D ARCH_ARMV7)
endif()

add_subdirectory(pkg)
add_subdirectory(pkg/ha)
add_subdirectory(appmgr)
add_subdirectory(app)
