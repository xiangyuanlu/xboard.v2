cmake_minimum_required(VERSION 3.16)

project(xboard)

execute_process(
    COMMAND ${CMAKE_CXX_COMPILER} -print-sysroot
    OUTPUT_VARIABLE XBOARD_COMPILER_SYSROOT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

if(XBOARD_COMPILER_SYSROOT AND NOT XBOARD_COMPILER_SYSROOT STREQUAL "/")
    set(XBOARD_SYSROOT_CURL_LIBRARY "${XBOARD_COMPILER_SYSROOT}/usr/lib/libcurl.so")
    if(EXISTS "${XBOARD_SYSROOT_CURL_LIBRARY}")
        set(CURL_LIBRARY "${XBOARD_SYSROOT_CURL_LIBRARY}" CACHE FILEPATH "libcurl from compiler sysroot" FORCE)
        set(CURL_LIBRARY_RELEASE "${XBOARD_SYSROOT_CURL_LIBRARY}" CACHE FILEPATH "libcurl from compiler sysroot" FORCE)
        if(EXISTS "${XBOARD_COMPILER_SYSROOT}/usr/include/curl/curl.h")
            set(CURL_INCLUDE_DIR "${XBOARD_COMPILER_SYSROOT}/usr/include" CACHE PATH "libcurl include directory" FORCE)
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/curl-7.61.1/include/curl/curl.h")
            set(CURL_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/curl-7.61.1/include" CACHE PATH "bundled libcurl include directory" FORCE)
        endif()
    endif()
endif()

SET(CMAKE_CXX_FLAGS_DEBUG "$ENV{CXXFLAGS} -O0 -Wall -ggdb3")
SET(CMAKE_CXX_FLAGS_RELEASE "$ENV{CXXFLAGS} -s -O3 -Wall")


add_subdirectory(internal)
add_subdirectory(cmd)
add_subdirectory(drivers)
add_subdirectory(north)
add_subdirectory(syswatch)
add_subdirectory(xwatchdog)
add_subdirectory(xmonit)
# add_subdirectory(test)




