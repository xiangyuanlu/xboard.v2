set(TARGET_NAME protocol_pkg)

# find_package(Protobuf 3 REQUIRED)

set(PROTO_EXE "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/grpc/cmake/tools/third_party/protobuf/protoc")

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
            # COMMAND  ${PROTOBUF_PROTOC_EXECUTABLE}
            COMMAND  ${PROTO_EXE}
			ARGS --cpp_out  ${CMAKE_CURRENT_LIST_DIR}
			-I ${CMAKE_CURRENT_LIST_DIR}
      # -I ${Protobuf_INCLUDE_DIR}
      -I $(CMAKE_SOURCE_DIR)/third_party/grpc/third_party/googleapis
	  -I $(CMAKE_SOURCE_DIR)/third_party/grpc/third_party/protobuf/src
			${msg}
			DEPENDS ${msg}
			COMMENT "Running C++ protocol buffer compiler on ${msg}"
		        VERBATIM)
endforeach()
# 设置文件属性为 GENERATED
set_source_files_properties(${PROTO_SRC} ${PROTO_HDRS} PROPERTIES GENERATED TRUE)
# 添加自定义target
add_custom_target(generate_pkg_proto ALL DEPENDS ${PROTO_SRC} ${PROTO_HDRS} COMMENT "generate pkg proto target" VERBATIM)

add_library(${TARGET_NAME} SHARED ${PROTO_SRC})

# message("123456 ${Protobuf_INCLUDE_DIR}")
# target_sources(${TARGET_NAME} PRIVATE
# # ${PROTO_SRC}
# )
# include(protobuf)
target_include_directories(${TARGET_NAME} PUBLIC
"./"
# "${Protobuf_INCLUDE_DIR}"
"${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/grpc/third_party/protobuf/src"
)

# target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../hird_party/grpc/cmake/tools/third_party/protobuf/")
# target_link_directories(${TARGET_NAME} PUBLIC "${CMAKE_CURRENT_LIST_DIR}/../../../../dist/app")

# target_link_libraries(${TARGET_NAME} PUBLIC
#   protobuf
#   # ${Protobuf_LIBRARIES}
# )
# set(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../../dist/platform")
# message("${CMAKE_CURRENT_LIST_DIR}/../../third_party/grpc/third_party/protobuf/src")

