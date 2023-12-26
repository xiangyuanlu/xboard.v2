set(TARGET_NAME xboard.v2)

add_compile_options(-fPIC)
set(CMAKE_CXX_STANDARD 17)

set(GIT_EXECUTABLE /usr/bin/git)

# 执行git rev-parse HEAD, 生成commitid, 将结果保存于变量GIT_SHA1
execute_process(COMMAND
  "${GIT_EXECUTABLE}" rev-parse HEAD
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE GIT_SHA1
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
 
# 执行git rev-parse --abbrev-ref HEAD, 生成branch name, 将结果保存于变量GIT_BRANCH
execute_process(COMMAND
  "${GIT_EXECUTABLE}" rev-parse --abbrev-ref HEAD
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE GIT_BRANCH
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
 
 
# 执行git log -1 --format=%ad --date=local, 生成提交日期, 将结果保存于变量GIT_DATE
execute_process(COMMAND
  "${GIT_EXECUTABLE}" log -1 --format=%ad --date=local
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE GIT_DATE
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
 
# 执行git log -1 --format=%s, 生成提交日志, 将结果保存于变量GIT_COMMIT_SUBJECT
execute_process(COMMAND
  "${GIT_EXECUTABLE}" log -1 --format=%s
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE GIT_COMMIT_SUBJECT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
 
# 上述变量初始化后，将其注入到模板文件version.cc.in中，生成version.cc
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/xboard/version.cc.in" "${CMAKE_CURRENT_SOURCE_DIR}/xboard/version.cc" @ONLY)

add_executable(${TARGET_NAME} xboard/main.cpp xboard/version.cc)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")

include(TargetArch)
include(libiconv)


target_architecture(output_var)

if(output_var MATCHES "armv5")
    message( "-- this is armv5")
elseif(output_var MATCHES "armv7")
    message( "-- this is armv7")
    target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_embedded/ld-linux-armhf.so.3,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_embedded")
    target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../dist/libsys")
elseif(output_var MATCHES "arm64")
    message( "-- this is arm64")
    if( DEFINED X_PRODUCT AND ( "${X_PRODUCT}" MATCHES "AU02")) 
      message( "-- this is arm64 au02")
    else()
      message( "-- this is arm64 xboard")
      target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_arm64/ld-linux-aarch64.so.1,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_arm64")
    endif()
    target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../dist/libsys")
elseif(output_var MATCHES "x86_64")
  #--no-as-needed不忽略没有用到的链接库，用高版本的GCC默认是as-needed的
  if(CMAKE_BUILD_TYPE)
    if(CMAKE_BUILD_TYPE MATCHES "Debug")
      message( "-- this is x86 in debug")
      target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../dist/libsys")
    else()     
      if( DEFINED X_PRODUCT AND  "${X_PRODUCT}" MATCHES "AU02" ) 
        message( "-- this is x86 in release au02")
      else()
        message( "-- this is x86 in release xboard")
        target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_centos")
      endif()
      target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../dist/libsys")
    endif()
  else()
    #默认不忽略
    if( DEFINED X_PRODUCT AND "${X_PRODUCT}" MATCHES "AU02") 
      message( "-- this is x86  au02")
    else()
      message( "-- this is x86  xboard")
      target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_centos")
    endif()
    target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../dist/libsys")
  endif()
else()
    message( "CMAKE_CPU_ARCHITECTURES:${output_var}")
endif()

target_include_directories(${TARGET_NAME} PUBLIC
        "./"
        "../")

target_link_libraries(${TARGET_NAME} PRIVATE 
appmgr 
c 
z 
pthread
dl
iconv
)

set(EXECUTABLE_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../dist/bin")
