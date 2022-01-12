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

# 二进制目标结果及依赖
BIN = xboard.v2
BIN_OBJS = $(OBJS)
BIN_LIBS = -L$(MAINPATH)/internal/appmgr -lappmgr \
		   -L$(MAINPATH)/internal/app/api -lapi_app \
		   -L$(MAINPATH)/internal/app/collect -lcollect_app \
		   -L$(MAINPATH)/internal/app/grpc -lgrpc_app \
		   -L$(MAINPATH)/internal/app/grpc/cli -lgrpc_cli \
		   -L$(MAINPATH)/internal/app/process -lprocess_app \
		   -L$(MAINPATH)/internal/pkg/util -lutil_internal_pkg \
		   -L$(MAINPATH)/internal/pkg/proto -lproto_internal_pkg \
		   -L$(MAINPATH)/pkg/cmdbapi -lcmdbapi_pkg \
		   -L${MAINPATH}/pkg/error -lerror_pkg \
		   -L${MAINPATH}/pkg/util/log -llog_pkg \
		   -L$(MAINPATH)/pkg/util/strings -lstrings_pkg \
		   -L$(MAINPATH)/pkg/util/os -los_pkg \
		   -L$(MAINPATH)/pkg/util/net/http/http_client -lhttp_client_pkg \
		   -L$(MAINPATH)/pkg/util/archive/tar -ltar_pkg \
		   -L$(MAINPATH)/third_party/handy -lhandy \
		   -L/usr/local/lib `pkg-config --libs protobuf grpc++` \
		   -lc -lz -lpthread -ldl

ifeq ($(ARCH), X86)
	BIN_LIBS += -L$(MAINPATH)/third_party/libgo/build -llibgo
endif

# 静态库目标结果及依赖
STATICLIB = 
STATICLIB_OBJS = 

# 动态库目标结果及依赖
DYNAMICLIB = 
DYNAMICLIB_OBJS = 

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
