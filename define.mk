# 编译选项
CROSS					= 
CC      				= $(CROSS)g++
CXX     				= $(CROSS)g++
CFLAGS  				= -std=c++17 -Wall

LD						= $(CROSS)g++
LDFLAGS 				= 

AR						= $(CROSS)ar
ARFLAGS 				= crs

SHFLAGS					= -fPIC -shared

# proto选项
PROTOC					= protoc
PROTOCPATH				= third_party/grpc/cmake/build/third_party/protobuf
GRPC_CPP_PLUGIN 		= grpc_cpp_plugin
GRPC_CPP_PLUGIN_PATH	= third_party/grpc/cmake/build

# 跨平台选项
ifeq ($(ARCH), X86)
	CFLAGS += -DLIBGO
endif

# 输出版本选项
ifeq ($(BUILD_TYPE), RELEASE)
	CFLAGS += -O2
else ifeq ($(BUILD_TYPE), TEST)
	CFLAGS += -DTEST -g
else
	CFLAGS += -g
endif

# 目录下所有目标文件, 比如.o文件
OBJS = $(patsubst %.c, %.o, $(wildcard *.c))
OBJS += $(patsubst %.cc, %.o, $(wildcard *.cc))
OBJS += $(patsubst %.cpp, %.o, $(wildcard *.cpp))

# 深度为1的子目录定义
SUBDIRS := $(shell find . -maxdepth 1 -type d)
SUBDIRS := $(basename $(patsubst ./%, %, $(SUBDIRS)))
OTHERDIRS = $(filter-out $(PRICOMPILEDIRS) $(EXCLUDEDIRS), $(SUBDIRS))

