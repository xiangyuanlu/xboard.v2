cmake_minimum_required(VERSION 3.14)

set(TARGET_NAME iec61850_driver)

# set(CMAKE_CXX_VISIBILITY_PRESET default)

# set(CMAKE_C_VISIBILITY_PRESET default)

add_library(${TARGET_NAME} MODULE)

target_sources(${TARGET_NAME} PRIVATE
        "iec61850.cpp"
        "iec61850_board.cpp"
        "iec61850_agent.cpp"
        "iec61850_blob_manager.cpp"
        "iec61850_command_builder.cpp"
        "iec61850_board_manager.cpp"
        "iec61850_thread_scheduler.cpp"
        "protocol/iec61850_command.cpp"
        "protocol/iec61850model.cpp"
        "protocol/tarball.cpp"
        "protocol/business/iec61850basebusiness.cpp"
        "protocol/connection/iec61850connection.cpp"
        "protocol/connection/iec61850singleconnection.cpp"
        "protocol/business/iec61850report.cpp"
        "protocol/business/iec61850reportpool.cpp"
        "protocol/business/comtrade_blob_base.cpp"
        "protocol/business/iec61850filecontrollor.cpp"
        "protocol/business/ftpfilecontrollor.cpp"
        "protocol/business/modbus_tcp_client.cpp"
        "protocol/business/iec61850controllor.cpp"
        "protocol/business/settingGroupManager.cpp"
        "protocol/business/iec61850writecontrollor.cpp"
        "protocol/business/iec61850reader.cpp"
       )

set_target_properties(${TARGET_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(61850)
include(XLib)
include(asio)
include(cinatra)
include(nlohmann_json)

execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" -print-sysroot
    OUTPUT_VARIABLE CURL_TARGET_SYSROOT
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(CURL_TARGET_SYSROOT)
    find_library(CURL_TARGET_LIBRARY
        NAMES curl
        PATHS
            "${CURL_TARGET_SYSROOT}/usr/lib"
            "${CURL_TARGET_SYSROOT}/usr/lib64"
            "${CURL_TARGET_SYSROOT}/lib"
            "${CURL_TARGET_SYSROOT}/lib64"
        NO_DEFAULT_PATH
    )
    if(NOT CURL_TARGET_LIBRARY)
        message(FATAL_ERROR
            "Target libcurl was not found in compiler sysroot: ${CURL_TARGET_SYSROOT}")
    endif()
    set(CURL_LIBRARY "${CURL_TARGET_LIBRARY}" CACHE FILEPATH
        "Target libcurl library" FORCE)
    set(CURL_LIBRARY_RELEASE "${CURL_TARGET_LIBRARY}" CACHE FILEPATH
        "Target libcurl release library" FORCE)
endif()
find_package(CURL REQUIRED)


target_include_directories(${TARGET_NAME} PRIVATE
# "${CMAKE_CURRENT_LIST_DIR}/../../third_party/libiec61850-1.5"
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/protocol"
"${CMAKE_CURRENT_LIST_DIR}/protocol/business"
"${CMAKE_CURRENT_LIST_DIR}/protocol/connection"

# "${CMAKE_CURRENT_LIST_DIR}/../../third_party"
# "${CMAKE_CURRENT_LIST_DIR}/../../pkg/util"
)


target_link_libraries(${TARGET_NAME} PRIVATE
       drivers::foundation
       fmt::fmt
       hal
       iec61850
       CURL::libcurl
       pthread
       platform_pkg
)

if(CURL_TARGET_LIBRARY)
    get_filename_component(CURL_TARGET_LIBRARY_REALPATH
        "${CURL_TARGET_LIBRARY}" REALPATH)
else()
    get_target_property(CURL_TARGET_LIBRARY_REALPATH
        CURL::libcurl IMPORTED_LOCATION)
endif()

if(NOT CURL_TARGET_LIBRARY_REALPATH
        OR NOT EXISTS "${CURL_TARGET_LIBRARY_REALPATH}")
    message(FATAL_ERROR
        "Unable to locate the target libcurl runtime library")
endif()

set(XBOARD_RUNTIME_LIB_DIR
    "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

set_target_properties(${TARGET_NAME} PROPERTIES
    BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH
        "\$ORIGIN/../libs;\$ORIGIN/../../xboard.v2/libs"
)

add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${XBOARD_RUNTIME_LIB_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CURL_TARGET_LIBRARY_REALPATH}"
        "${XBOARD_RUNTIME_LIB_DIR}/libcurl.so.4"
    COMMENT "Copying target libcurl runtime library"
)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/plugins")

