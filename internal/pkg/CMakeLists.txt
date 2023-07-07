set(TARGET_NAME platform_pkg)

add_library(${TARGET_NAME} SHARED)

set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/libs")

include(protobuf)

target_include_directories(${TARGET_NAME} PUBLIC
"${CMAKE_CURRENT_LIST_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../"
"${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/third_party/protobuf/src"
)

if (NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/cmake/tools/protoc")
#执行命令先编译protoc工具
message("build protoc tool start")
execute_process(
            COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/protoc/protoc.sh
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/third_party/grpc/
    )
message("build protoc tool end")
endif()

execute_process(
            COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/protoc/protobuf.sh ${CMAKE_CURRENT_LIST_DIR}
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    )

set(PROTO_EXE "${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/cmake/tools/protoc")

#获取需要编译的proto文件
file(GLOB_RECURSE DIR_PROTOS ${CMAKE_CURRENT_LIST_DIR}/*.proto)
set(PROTO_SRC "")
set(PROTO_HDRS "")
foreach(msg ${DIR_PROTOS})
	get_filename_component(FIL_WE ${msg} NAME_WE)
    get_filename_component(FIL_PATH ${msg} DIRECTORY)
	list(APPEND PROTO_SRC "${FIL_PATH}/${FIL_WE}.pb.cc")
	list(APPEND PROTO_HDRS "${FIL_PATH}/${FIL_WE}.pb.h")
	# 使用自定义命令
	add_custom_command(
		OUTPUT "${FIL_PATH}/${FIL_WE}.pb.cc"
		"${FIL_PATH}/${FIL_WE}.pb.h"
            COMMAND  ${PROTO_EXE}
		ARGS --cpp_out  ${CMAKE_CURRENT_LIST_DIR}
		-I ${CMAKE_CURRENT_LIST_DIR}
		-I $(CMAKE_SOURCE_DIR)/third_party/grpc/third_party/protobuf/src
        -I $(CMAKE_SOURCE_DIR)/third_party/grpc/third_party/googleapis
		${msg}
		DEPENDS ${msg}
		COMMENT "Running C++ protocol buffer compiler on ${msg}"
		VERBATIM)
endforeach()
# 设置文件属性为 GENERATED
set_source_files_properties(${PROTO_SRC} ${PROTO_HDRS} PROPERTIES GENERATED TRUE)
# 添加自定义target
add_custom_target(generate_pkg_proto ALL DEPENDS ${PROTO_SRC} ${PROTO_HDRS} COMMENT "generate pkg proto target" VERBATIM)

target_sources(${TARGET_NAME} PRIVATE
        "env/env.cpp"
        "util/valuetrans.cpp"
        ${PROTO_SRC}
        )

target_link_libraries(${TARGET_NAME} PRIVATE
atomic
protobuf::libprotobuf
)

add_custom_target(clean_so
ALL
COMMAND "rm" "-rf" "libprotobuf-lite.so*"
COMMAND "rm" "-rf" "libprotobuf-lited.so*"
COMMAND "rm" "-rf" "libprotoc.so*"
COMMAND "rm" "-rf" "libprotocd.so*"
COMMAND "rm" "-rf" "libprotobuf.so"
COMMAND "rm" "-rf" "libprotobufd.so"
WORKING_DIRECTORY "${LIBRARY_OUTPUT_PATH}/"
DEPENDS platform_pkg libprotoc protoc
)