set(TARGET_NAME iec61850_collector)

add_compile_options(-fPIC)
set(CMAKE_CXX_STANDARD 17)

# 直接添加iec61850驱动源文件，因为iec61850_driver是MODULE库，不能直接链接
# 我们需要直接编译这些源文件
add_executable(${TARGET_NAME} 
    main.cpp
    # IEC61850驱动源文件
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/iec61850_agent.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/iec61850_board.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/iec61850_blob_manager.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/iec61850_command_builder.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/iec61850_board_manager.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/iec61850_thread_scheduler.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/iec61850_command.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/iec61850model.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/tarball.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850basebusiness.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/connection/iec61850connection.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/connection/iec61850singleconnection.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850report.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850reportpool.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850filecontrollor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850controllor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/settingGroupManager.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850writecontrollor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business/iec61850reader.cpp
)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../cmake;${CMAKE_MODULE_PATH}")

include(TargetArch)
include(libiconv)

target_architecture(output_var)

if(output_var MATCHES "armv5")
    message("-- this is armv5")
elseif(output_var MATCHES "armv7")
    message("-- this is armv7")
    target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_embedded/ld-linux-armhf.so.3,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_embedded")
    target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../dist/libsys")
elseif(output_var MATCHES "arm64")
    message("-- this is arm64")
    if( DEFINED X_PRODUCT AND ( "${X_PRODUCT}" MATCHES "AU02")) 
      message("-- this is arm64 au02")
    else()
      message("-- this is arm64 xboard")
      target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_arm64/ld-linux-aarch64.so.1,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_arm64")
    endif()
    target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../dist/libsys")
elseif(output_var MATCHES "x86_64")
  if(CMAKE_BUILD_TYPE)
    if(CMAKE_BUILD_TYPE MATCHES "Debug")
      message("-- this is x86 in debug")
      target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../dist/libsys")
    else()     
      if( DEFINED X_PRODUCT AND  "${X_PRODUCT}" MATCHES "AU02" ) 
        message("-- this is x86 in release au02")
      else()
        message("-- this is x86 in release xboard")
        target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_centos")
      endif()
      target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../dist/libsys")
    endif()
  else()
    if( DEFINED X_PRODUCT AND "${X_PRODUCT}" MATCHES "AU02") 
      message("-- this is x86  au02")
    else()
      message("-- this is x86  xboard")
      target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_centos")
    endif()
    target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../dist/libsys")
  endif()
else()
    message("CMAKE_CPU_ARCHITECTURES:${output_var}")
endif()

target_include_directories(${TARGET_NAME} PUBLIC
        "./"
        "../../"
        "${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850"
        "${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol"
        "${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/business"
        "${CMAKE_CURRENT_LIST_DIR}/../../drivers/iec61850/protocol/connection")

# 包含必要的CMake模块
include(XLib)
include(61850)
include(abseil)
include(nlohmann_json)
include(CheckLibraryExists)
include(protobuf)

# 检查并链接atomic库（ARM架构上使用64位原子操作需要）
check_library_exists(atomic __atomic_load_8 "" HAVE_CXX_LIBATOMIC)
if(HAVE_CXX_LIBATOMIC)
    message(STATUS "Found libatomic library")
else()
    message(STATUS "libatomic library not found, but will try to link anyway")
endif()

# 链接IEC61850驱动库和依赖库
# 注意：由于iec61850_driver是MODULE库，我们直接编译了源文件，所以不需要链接iec61850_driver
# drivers::foundation已经PUBLIC链接了大部分依赖，会自动传递
# 但为了确保编译通过，显式链接一些关键库
target_link_libraries(${TARGET_NAME} PRIVATE 
    drivers::foundation  # 会自动传递xlib::utils, xlib::error, absl::strings, nlohmann_json等
    platform_pkg        # 包含protobuf库
    protobuf::libprotobuf  # protobuf库（显式链接）
    hal
    fmt::fmt
    iec61850
    xlib::utils      # log库（虽然foundation会传递，但显式链接更安全）
    xlib::error      # error_code库
    atomic           # ARM架构上使用64位原子操作需要
    c 
    z 
    pthread
    dl
    iconv
)

set(EXECUTABLE_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/bin")
