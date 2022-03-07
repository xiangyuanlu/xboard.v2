# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#-----------------------主要编译参数------------------------------#

# 指定头文件目录
INC = -I$(MAINPATH) -I$(MAINPATH)/third_party/spdlog/include -I$(MAINPATH)/third_party/stxxl/build/install/include -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src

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
DYNAMICLIB = libapi_app.so
DYNAMICLIB_OBJS = $(OBJS)
DYNAMICLIB_LIBS = -L$(MAINPATH)/internal/appmgr -lappmgr \
				  -L$(MAINPATH)/internal/app/collect -lcollect_app \
				  -L$(MAINPATH)/internal/app/north -lnorth_app \
				  -L$(MAINPATH)/internal/app/strategy -lstrategy_app \
				  -L$(MAINPATH)/internal/app/tsdb -ltsdb_app \
				  -L$(MAINPATH)/internal/pkg/env -lenv_internal_pkg \
				  -L$(MAINPATH)/internal/pkg/proto/collect -lcollect_proto_internal_pkg \
				  -L$(MAINPATH)/internal/pkg/proto/north -lnorth_proto_internal_pkg \
				  -L$(MAINPATH)/internal/pkg/proto/strategy -lstrategy_proto_internal_pkg \
				  -L$(MAINPATH)/internal/pkg/proto/tsdb -ltsdb_proto_internal_pkg \
				  -L$(MAINPATH)/pkg/error -lerror_pkg \
				  -L$(MAINPATH)/pkg/util/archive/tar -ltar_pkg \
				  -L$(MAINPATH)/pkg/util/log -llog_pkg \
				  -L$(MAINPATH)/pkg/util/net/url -lurl_pkg \
				  -L$(MAINPATH)/pkg/util/os -los_pkg \
				  -L$(MAINPATH)/pkg/util/strings -lstrings_pkg \
				  -L$(MAINPATH)/pkg/util/time -ltime_pkg \
				  -L$(MAINPATH)/third_party/handy -lhandy

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
