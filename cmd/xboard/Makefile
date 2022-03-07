# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#-----------------------主要编译参数------------------------------#

# 指定头文件目录
INC = -I$(MAINPATH) -I$(MAINPATH)/third_party/spdlog/include

# 优先编译和排除子目录，优先编译子目录会优先编译，排除子目录不编译
PRICOMPILEDIRS = 
EXCLUDEDIRS = 

# 二进制目标结果及依赖（如果grpc已安装，则pkg-config --libs protobuf grpc++获取依赖库）
BIN = xboard.v2
BIN_OBJS = $(OBJS)
BIN_LIBS = -L$(MAINPATH)/internal/appmgr -lappmgr \
		   -L$(MAINPATH)/internal/pkg/env -lenv_internal_pkg \
		   -L$(MAINPATH)/pkg/error -lerror_pkg \
		   -L$(MAINPATH)/pkg/util/log -llog_pkg \
		   -L$(MAINPATH)/pkg/util/strings -lstrings_pkg \
		   -lc -lz -lpthread -ldl# -lprofiler

ifeq ($(ENABLETCMALLOC), enable)
	BIN_LIBS += -L$(MAINPATH)/third_party/gperftools/build/install/lib -ltcmalloc_minimal
endif

# 静态库目标结果及依赖
STATICLIB = 
STATICLIB_OBJS = 

# 动态库目标结果及依赖
DYNAMICLIB = 
DYNAMICLIB_OBJS = 
DYNAMICLIB_LIBS = 

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
