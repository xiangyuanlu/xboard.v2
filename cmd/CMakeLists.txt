set(TARGET_NAME xboard.v2)

add_compile_options(-fPIC)
set(CMAKE_CXX_STANDARD 17)


add_executable(${TARGET_NAME} xboard/main.cpp)

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../cmake;${CMAKE_MODULE_PATH}")

include(TargetArch)
target_architecture(output_var)
if(output_var MATCHES "armv5")    
    message( "-- this is armv5")
elseif(output_var MATCHES "x86_64")
    message( "-- this is x86")
    target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_centos")
    ##--no-as-needed不忽略没有用到的链接库，用高版本的GCC默认是as-needed的
elseif(output_var MATCHES "armv7")
    message( "-- this is armv7")
    target_link_options(${TARGET_NAME} PUBLIC "LINKER:-disable-new-dtags,--no-as-needed,--dynamic-linker=/opt/data/glusterfsdata/mount/xboard/libsystem_embedded/ld-linux-armhf.so.3,-rpath=/opt/data/glusterfsdata/mount/xboard/libsystem_embedded")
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
)



set(EXECUTABLE_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../dist/bin")
