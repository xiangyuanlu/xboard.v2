# Install script for directory: /home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX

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
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/OpenXLSX/headers" TYPE FILE FILES "/home/xbrother/code/xboard.v2/build/_deps/openxlsx-build/OpenXLSX/OpenXLSX-Exports.hpp")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/OpenXLSX/headers" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLCell.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLCellIterator.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLCellRange.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLCellReference.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLCellValue.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLColor.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLColumn.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLCommandQuery.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLConstants.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLContentTypes.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLDateTime.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLDocument.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLException.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLFormula.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLIterator.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLProperties.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLRelationships.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLRow.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLRowData.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLSharedStrings.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLSheet.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLWorkbook.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLXmlData.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLXmlFile.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLXmlParser.hpp"
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/headers/XLZipArchive.hpp"
    )
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/OpenXLSX" TYPE FILE FILES "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/OpenXLSX.hpp")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xlibx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE STATIC_LIBRARY FILES "/home/xbrother/code/xboard.v2/build/output/libOpenXLSX.a")
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX" TYPE FILE FILES
    "/home/xbrother/code/xboard.v2/third_party/OpenXLSX-0.3.3/OpenXLSX/OpenXLSXConfig.cmake"
    "/home/xbrother/code/xboard.v2/build/_deps/openxlsx-build/OpenXLSX/OpenXLSX/OpenXLSXConfigVersion.cmake"
    )
endif()

if("x${CMAKE_INSTALL_COMPONENT}x" STREQUAL "xUnspecifiedx" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX/OpenXLSXTargets.cmake")
    file(DIFFERENT EXPORT_FILE_CHANGED FILES
         "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX/OpenXLSXTargets.cmake"
         "/home/xbrother/code/xboard.v2/build/_deps/openxlsx-build/OpenXLSX/CMakeFiles/Export/lib/cmake/OpenXLSX/OpenXLSXTargets.cmake")
    if(EXPORT_FILE_CHANGED)
      file(GLOB OLD_CONFIG_FILES "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX/OpenXLSXTargets-*.cmake")
      if(OLD_CONFIG_FILES)
        message(STATUS "Old export file \"$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX/OpenXLSXTargets.cmake\" will be replaced.  Removing files [${OLD_CONFIG_FILES}].")
        file(REMOVE ${OLD_CONFIG_FILES})
      endif()
    endif()
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX" TYPE FILE FILES "/home/xbrother/code/xboard.v2/build/_deps/openxlsx-build/OpenXLSX/CMakeFiles/Export/lib/cmake/OpenXLSX/OpenXLSXTargets.cmake")
  if("${CMAKE_INSTALL_CONFIG_NAME}" MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/cmake/OpenXLSX" TYPE FILE FILES "/home/xbrother/code/xboard.v2/build/_deps/openxlsx-build/OpenXLSX/CMakeFiles/Export/lib/cmake/OpenXLSX/OpenXLSXTargets-release.cmake")
  endif()
endif()

