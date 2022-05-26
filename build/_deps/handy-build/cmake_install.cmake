# Install script for directory: /home/xbrother/code/xboard.v2/third_party/handy

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "/usr/local")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Install shared libraries without execute permission?
if(NOT DEFINED CMAKE_INSTALL_SO_NO_EXE)
  set(CMAKE_INSTALL_SO_NO_EXE "1")
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE STATIC_LIBRARY FILES "/home/xbrother/code/xboard.v2/build/_deps/handy-build/libhandy_s.a")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/handy" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/codec.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/conf.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/conn.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/daemon.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/event_base.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/file.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/handy.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/handy-imp.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/http.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/logging.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/net.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/poller.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/port_posix.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/slice.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/stat-svr.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/status.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/threads.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/udp.h"
    "/home/xbrother/code/xboard.v2/third_party/handy/handy/util.h"
    )
endif()

