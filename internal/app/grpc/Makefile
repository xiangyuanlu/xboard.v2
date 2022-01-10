# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

# 排除目录
EXCLUDEDIRS := .git

# 深度为1的子目录
SUBDIRS := $(shell find . -maxdepth 1 -type d)

# 去掉目录名前面的./
SUBDIRS := $(basename $(patsubst ./%, %, $(SUBDIRS)))

# 过滤指定目录
SUBDIRS := $(filter-out $(EXCLUDEDIRS), $(SUBDIRS))

# 本目录下源文件, 比如.c .cc .cpp文件
SRCS = $(wildcard *.c)
SRCS += $(wildcard $.cc)
SRCS += $(wildcard $.cpp)

# 本目录下目标文件, 比如.o文件
OBJS = $(patsubst %.c, %.o, $(wildcard *.c))
OBJS += $(patsubst %.cc, %.o, $(wildcard *.cc))
OBJS += $(patsubst %.cpp, %.o, $(wildcard *.cpp))

# 指定头文件目录
INC = -I$(MAINPATH) -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src -I$(MAINPATH)/third_party/grpc/include -I$(MAINPATH)/third_party/grpc/third_party/abseil-cpp -I$(MAINPATH)/third_party/spdlog/include

# 指定库文件目录及依赖库
LIB = -L$(MAINPATH)

# 目标结果
TARGET = libgrpc_base.a libgrpc_app.a libgrpc_cli.a

# 伪目标
.PHONY: all clean

# 生成目标结果
all: $(TARGET)

# 遍历子目录执行make
subdirs:
	$(foreach DIR, $(SUBDIRS), make -C $(DIR) all;)

# 第一行依赖关系: 冒号后面为依赖文件, 比如.o文件
# 第二行规则: $@表示输出目标结果, $^表示依赖文件
libgrpc_base.a: board.pb.o board.grpc.pb.o
	$(AR) $(ARFLAGS) $@ $^
libgrpc_app.a: grpc_app.o
	$(AR) $(ARFLAGS) $@ $^
libgrpc_cli.a: grpc_cli.o
	$(AR) $(ARFLAGS) $@ $^

# .o文件由相应.c .cc .cpp文件生成
%.o: %.c
	$(CC) -c $^ $(INC) $(CFLAGS)
%.o: %.cc
	$(CC) -c $^ $(INC) $(CFLAGS)
%.o: %.cpp
	$(CC) -c $^ $(INC) $(CFLAGS)

# 生成pb源文件
.PRECIOUS: %.grpc.pb.cc
%.grpc.pb.cc: %.proto
	$(MAINPATH)/$(PROTOCPATH)/$(PROTOC) -I$(CURPATH) -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src --grpc_out=$(CURPATH) --plugin=protoc-gen-grpc=$(MAINPATH)/$(GRPC_CPP_PLUGIN_PATH)/$(GRPC_CPP_PLUGIN) $<
.PRECIOUS: %.pb.cc
%.pb.cc: %.proto
	$(MAINPATH)/$(PROTOCPATH)/$(PROTOC) -I$(CURPATH) -I$(MAINPATH)/third_party/grpc/third_party/protobuf/src --cpp_out=$(CURPATH) $<

# 删除目标和可执行文件
clean: cleansubdirs
	rm -f $(OBJS) $(TARGET) *.pb.cc *.pb.h

# 遍历子目录执行make clean
cleansubdirs:
	$(foreach DIR, $(SUBDIRS), make -C $(DIR) clean;)

