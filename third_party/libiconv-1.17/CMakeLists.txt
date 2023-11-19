cmake_minimum_required(VERSION 3.16)

project(iconv)

message( ====> ${CMAKE_CURRENT_LIST_DIR} )

target_architecture(output_var)

if(output_var MATCHES "armv5")
    message( "-- this is armv5")
    set(ICONV_ARCH "armv5")
elseif(output_var MATCHES "armv7")
    message( "-- this is armv7")
    set(ICONV_ARCH "armv7")
elseif(output_var MATCHES "x86_64")
    message( "-- this is x86_64")
    set(ICONV_ARCH "x86_64")
else()
    message( "CMAKE_CPU_ARCHITECTURES:${output_var}")
endif()

execute_process(COMMAND bash build.sh ${ICONV_ARCH} ${CMAKE_CURRENT_LIST_DIR} 
                WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}  )
