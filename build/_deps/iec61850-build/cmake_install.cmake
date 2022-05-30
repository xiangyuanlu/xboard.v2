# Install script for directory: /home/xbrother/code/xboard.v2/third_party/libiec61850-1.5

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
    set(CMAKE_INSTALL_CONFIG_NAME "Debug")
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

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xDevelopmentx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/libiec61850" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/hal_base.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/hal_time.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/hal_thread.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/hal_filesystem.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/hal_ethernet.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/hal_socket.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/hal/inc/tls_config.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/common/inc/libiec61850_common_api.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/common/inc/linked_list.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_client.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_common.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_server.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_model.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_cdc.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_dynamic_model.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/iec61850/inc/iec61850_config_file_parser.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/mms_value.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/mms_common.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/mms_types.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/mms_type_spec.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/mms_client_connection.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/mms_server.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/mms/inc/iso_connection_parameters.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/goose/goose_subscriber.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/goose/goose_receiver.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/goose/goose_publisher.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/sampled_values/sv_subscriber.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/sampled_values/sv_publisher.h"
    "/home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/src/logging/logging_api.h"
    )
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for each subdirectory.
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/hal/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/src/cmake_install.cmake")

endif()

