# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#-----------------------主要编译参数------------------------------#

# 指定头文件目录
INC = -I$(MAINPATH) -I$(MAINPATH)/third_party/spdlog/include -I$(MAINPATH)/third_party/grpc/cmake/build/install/include -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src -I$(MAINPATH)/third_party/nlohmann_json-3.9.1/include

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
DYNAMICLIB = libnorth_app.so
DYNAMICLIB_OBJS = $(OBJS)
DYNAMICLIB_LIBS = -L$(MAINPATH)/internal/appmgr -lappmgr \
				  -L$(MAINPATH)/internal/pkg/env -lenv_internal_pkg \
				  -L$(MAINPATH)/internal/pkg/proto/north -lnorth_proto_internal_pkg \
				  -L$(MAINPATH)/internal/pkg/util -lutil_internal_pkg \
				  -L$(MAINPATH)/pkg/error -lerror_pkg \
				  -L$(MAINPATH)/pkg/util/log -llog_pkg \
				   -L$(MAINPATH)/pkg/util/md5 -lmd5_pkg \
				  -L$(MAINPATH)/third_party/sqlite/build/install/lib -lsqlite3

ifeq ($(ENABLEGRPC), enable)
	DYNAMICLIB_LIBS += -L$(MAINPATH)/internal/app/north/cli -lnorth_grpc_cli
endif

ifeq ($(ENABLEMDBX), enable)
	DYNAMICLIB_LIBS += -L$(MAINPATH)/internal/pkg/mdbx -lmdbx_internal_pkg
endif

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
