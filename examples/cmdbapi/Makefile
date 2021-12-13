# 指定根目录
MAINPATH = $(PWD)/../../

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
INC = -I$(MAINPATH)

# 指定库文件目录及依赖库
LIB = -L$(MAINPATH)/pkg/cmdbapi -lcmdbapi -L$(MAINPATH)/pkg/util/net/http/http_client -lhttp_client -L$(MAINPATH)/third_party/handy -lhandy -L/usr/local/lib `pkg-config --libs protobuf grpc++` -lpthread

# 目标结果
TARGET = cmdbapi_example

# 伪目标
.PHONY: all clean

# 生成目标结果
all: $(TARGET)

# 遍历子目录执行make
subdirs:
	$(foreach DIR, $(SUBDIRS), make -C $(DIR) all;)

# 第一行依赖关系: 冒号后面为依赖文件, 比如.o文件
# 第二行规则: $@表示输出目标结果, $^表示依赖文件
$(TARGET): $(OBJS)
	$(LD) -o $@ $^ $(LIB)

# .o文件由相应.c .cc .cpp文件生成
%.o: %.c
	$(CC) -c $^ $(INC) $(CFLAGS)
%.o: %.cc
	$(CC) -c $^ $(INC) $(CFLAGS)
%.o: %.cpp
	$(CC) -c $^ $(INC) $(CFLAGS)

# 删除目标和可执行文件
clean: cleansubdirs
	rm -f $(OBJS) $(TARGET)

# 遍历子目录执行make clean
cleansubdirs:
	$(foreach DIR, $(SUBDIRS), rm -rf $(DIR);)

