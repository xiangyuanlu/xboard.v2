cmake_minimum_required(VERSION 3.16)

project(iconv)

message( ====> ${CMAKE_CURRENT_LIST_DIR} )

target_architecture(output_var)

if(output_var MATCHES "armv5")
    set(ICONV_ARCH "armv5")
elseif(output_var MATCHES "armv7")
    set(ICONV_ARCH "armv7")
elseif(output_var MATCHES "arm64")
    set(ICONV_ARCH "arm64")
elseif(output_var MATCHES "x86_64")
    set(ICONV_ARCH "x86_64")
else()
    message( "CMAKE_CPU_ARCHITECTURES:${output_var}")
endif()

execute_process(
    COMMAND bash build.sh ${ICONV_ARCH} ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_C_COMPILER}
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
    RESULT_VARIABLE ICONV_BUILD_RESULT
)

if(NOT ICONV_BUILD_RESULT EQUAL 0)
    message(FATAL_ERROR "libiconv build failed with exit code ${ICONV_BUILD_RESULT}")
endif()
