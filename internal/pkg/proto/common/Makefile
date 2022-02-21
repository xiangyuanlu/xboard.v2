# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#-----------------------主要编译参数------------------------------#

# 指定头文件目录
INC = -I$(MAINPATH) -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src

# 优先编译和排除子目录，优先编译子目录会优先编译，排除子目录不编译
PRICOMPILEDIRS = 
EXCLUDEDIRS = 

# 二进制目标结果及依赖
BIN = 
BIN_OBJS = 
BIN_LIBS = 

# 静态库目标结果及依赖
STATICLIB = 
STATICLIB_OBJS = 

# 动态库目标结果及依赖
DYNAMICLIB = libcommon_proto_internal_pkg.so
DYNAMICLIB_OBJS = common.pb.o
DYNAMICLIB_LIBS = -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/protobuf -lprotobuf-lite

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
