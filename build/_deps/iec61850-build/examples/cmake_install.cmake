# Install script for directory: /home/xbrother/code/xboard.v2/third_party/libiec61850-1.5/examples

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

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for each subdirectory.
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_simple/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_basic_io/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_password_auth/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_write_handler/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_control/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_dynamic/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_config_file/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_complex_array/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_threadless/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_61400_25/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_setting_groups/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_logging/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_files/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_substitution/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_service_tracking/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_deadband/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example1/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example2/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example_control/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example4/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example5/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example_reporting/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example_log/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example_array/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example_files/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_example_async/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/iec61850_client_file_async/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/mms_utility/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/server_example_goose/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/goose_observer/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/goose_subscriber/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/goose_publisher/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/sv_subscriber/cmake_install.cmake")
  include("/home/xbrother/code/xboard.v2/build/_deps/iec61850-build/examples/sv_publisher/cmake_install.cmake")

endif()

