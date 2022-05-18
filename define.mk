#--------------------------目录选项--------------------------#
# 编译源码根目录
MAINPTH					= /home/daiwei/cpp/xboard


#--------------------------编译选项--------------------------#
#CROSSPATH 交叉工具链目录，比如/home/daiwei/gcc_arm-linux-gnueabihf/bin/ 
#CROSSPREFIX 工具链名称前缀，比如arm-linux-gnueabihf-
ifeq ($(ARCH), armv5)
CROSSPATH				=/usr/local/sdk-xbm/bin/
CROSSPREFIX				=arm-linux-
else ifeq ($(ARCH), armv7l)
CROSSPATH				=/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/
CROSSPREFIX				=arm-linux-
else 
CROSSPATH				=
CROSSPREFIX				=
endif

#CC编译器
CC      				= $(CROSSPATH)$(CROSSPREFIX)gcc

#CXX编译器
CXX     				= $(CROSSPATH)$(CROSSPREFIX)g++

#默认CC编译参数
CFLAGS  				= -fPIC -Wall

#默认CXX编译参数
CXXFLAGS  				= -std=c++17 -fPIC -Wall

#二进制链接器
LD						= $(CROSSPATH)$(CROSSPREFIX)g++

#二进制链接参数
ifeq ($(ARCH), x86-ke)
LDFLAGS 				= -Wl,-disable-new-dtags,-rpath='/opt/data/glusterfsdata/mount/xboard/libsystem_centos',-dynamic-linker='/opt/data/glusterfsdata/mount/xboard/libsystem_centos/ld-linux-x86-64.so.2'
#LDFLAGS 				=
else ifeq ($(ARCH), armv7l)
LDFLAGS 				= -Wl,-disable-new-dtags,-rpath='/opt/data/glusterfsdata/mount/xboard/libsystem_embedded',-dynamic-linker='/opt/data/glusterfsdata/mount/xboard/libsystem_embedded/ld-linux-armhf.so.3'
else 
LDFLAGS 				=
endif

#AR静态打包
AR						= $(CROSSPATH)$(CROSSPREFIX)ar

#默认静态打包参数
ARFLAGS 				= crs

#默认动态打包参数
SHFLAGS					= -fPIC -shared

#Strip工具
STRIP					= @echo


#--------------------------proto选项--------------------------#
#protoc编译器
PROTOC					= protoc

#protoc目录
PROTOCPATH				= third_party/grpc/cmake/tools/third_party/protobuf

#grpc的c++插件
GRPC_CPP_PLUGIN 		= grpc_cpp_plugin

#grpc的c++插件目录
GRPC_CPP_PLUGIN_PATH	= third_party/grpc/cmake/tools


#--------------------------跨平台选项--------------------------#
# 是否启用grpc库及grpc应用
ENABLEGRPC =

# 是否启用libgo库
ENABLELIBGO =

# Sqlite跨平台选项
SQLITEHOST = 

# 是否启用mdbx库
ENABLEMDBX = 

ifeq ($(ARCH), x86)
	CFLAGS +=  -DLIBMDBX -DPUSHDIRECT 
	CXXFLAGS +=  -DLIBMDBX -DPUSHDIRECT
	ENABLEGRPC = enable
	#CFLAGS += -DLIBGO
	#CXXFLAGS += -DLIBGO
	ENABLELIBGO = disable
	ENABLEMDBX = enable
else ifeq ($(ARCH), x86-ke)
	CFLAGS +=  -DLIBMDBX -DPUSHDIRECT 
	CXXFLAGS +=  -DLIBMDBX -DPUSHDIRECT
	ENABLEGRPC = enable
	#CFLAGS += -DLIBGO
	#CXXFLAGS += -DLIBGO
	ENABLELIBGO = disable
	ENABLEMDBX = enable
else ifeq ($(ARCH), arm)
	CFLAGS += -DBIT32 -DPUSHDIRECT
	CXXFLAGS += -DBIT32 -DPUSHDIRECT
	ENABLEGRPC = disable
	ENABLELIBGO = disable
	SQLITEHOST = arm-linux
	ENABLEMDBX = disable
else ifeq ($(ARCH), armv5)
	CFLAGS += -DBIT32 -DPUSHDIRECT
	CXXFLAGS += -DBIT32 -DPUSHDIRECT
	ENABLEGRPC = disable
	ENABLELIBGO = disable
	SQLITEHOST = arm-linux
	ENABLEMDBX = disable
else ifeq ($(ARCH), armv7l)
	CFLAGS += -DBIT32 -DPUSHDIRECT
	CXXFLAGS += -DBIT32 -DPUSHDIRECT
	ENABLEGRPC = disable
	ENABLELIBGO = disable
	SQLITEHOST = arm-linux
	ENABLEMDBX = disable
endif


#--------------------------输出版本选项--------------------------#
# 输出版本支持release、test、debug
ifeq ($(BUILD_TYPE), release)
	CFLAGS += -Os
	CXXFLAGS += -Os
	STRIP = $(CROSSPATH)$(CROSSPREFIX)strip -s -R .comment --strip-unneeded
else ifeq ($(BUILD_TYPE), test)
	CFLAGS += -DTEST -g
	CXXFLAGS += -DTEST -g
else
	CFLAGS += -g
	CXXFLAGS += -g
endif


#--------------------------目标文件选项--------------------------#
# 目录下所有目标文件, 比如.o文件
OBJS = $(patsubst %.c, %.o, $(wildcard *.c))
OBJS += $(patsubst %.cc, %.o, $(wildcard *.cc))
OBJS += $(patsubst %.cpp, %.o, $(wildcard *.cpp))


#--------------------------目录选项--------------------------#
# 深度为1的子目录定义
SUBDIRS := $(shell find . -maxdepth 1 -type d)
SUBDIRS := $(patsubst .%, %, $(SUBDIRS))
SUBDIRS := $(patsubst /%, %, $(SUBDIRS))
OTHERDIRS = $(filter-out $(PRICOMPILEDIRS) $(EXCLUDEDIRS), $(SUBDIRS))

