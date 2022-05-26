# Install script for directory: /home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8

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
  foreach(file
      "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so.34.0.8"
      "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so.34"
      )
    if(EXISTS "${file}" AND
       NOT IS_SYMLINK "${file}")
      file(RPATH_CHECK
           FILE "${file}"
           RPATH "")
    endif()
  endforeach()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE SHARED_LIBRARY FILES
    "/home/xbrother/code/xboard.v2/build/_deps/snmp++-build/libsnmp++.so.34.0.8"
    "/home/xbrother/code/xboard.v2/build/_deps/snmp++-build/libsnmp++.so.34"
    )
  foreach(file
      "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so.34.0.8"
      "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so.34"
      )
    if(EXISTS "${file}" AND
       NOT IS_SYMLINK "${file}")
      if(CMAKE_INSTALL_DO_STRIP)
        execute_process(COMMAND "/usr/bin/strip" "${file}")
      endif()
    endif()
  endforeach()
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so")
    file(RPATH_CHECK
         FILE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so"
         RPATH "")
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE SHARED_LIBRARY FILES "/home/xbrother/code/xboard.v2/build/_deps/snmp++-build/libsnmp++.so")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/usr/bin/strip" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/libsnmp++.so")
    endif()
  endif()
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE STATIC_LIBRARY FILES "/home/xbrother/code/xboard.v2/build/_deps/snmp++-build/libsnmp++_static.a")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include" TYPE FILE FILES "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/libsnmp.h")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/snmp_pp" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/address.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/asn1.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/auth_priv.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/collect.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/config_snmp_pp.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/counter.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/ctr64.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/eventlist.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/eventlistholder.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/gauge.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/idea.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/integer.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/IPv6Utility.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/log.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/md5.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/mp_v3.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/msec.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/msgqueue.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/notifyqueue.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/octet.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/oid.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/oid_def.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/pdu.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/reentrant.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/sha.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/smi.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/smival.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/snmp_pp.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/snmperrs.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/snmpmsg.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/target.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/timetick.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/userdefined.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/usertimeout.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/usm_v3.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/uxsnmp.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/v3.h"
    "/home/xbrother/code/xboard.v2/third_party/snmp++-3.4.8/include/snmp_pp/vb.h"
    )
endif()

