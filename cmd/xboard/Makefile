# 指定根目录
MAINPATH = $(realpath $(PWD)/../../)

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
LIB = -L$(MAINPATH)/internal/appmgr -lappmgr \
	  -L$(MAINPATH)/internal/app/api -lapi_app \
	  -L$(MAINPATH)/internal/app/collect -lcollect_app \
	  -L$(MAINPATH)/internal/app/grpc -lgrpc_app -lgrpc_base -lgrpc_cli \
	  -L$(MAINPATH)/internal/app/process -lprocess_app \
	  -L$(MAINPATH)/internal/pkg/util -lutil_internal_pkg \
	  -L$(MAINPATH)/pkg/cmdbapi -lcmdbapi_pkg \
	  -L${MAINPATH}/pkg/error -lerror_pkg \
	  -L${MAINPATH}/pkg/util/log -llog_pkg \
	  -L$(MAINPATH)/pkg/util/strings -lstrings_pkg \
	  -L$(MAINPATH)/pkg/util/os -los_pkg \
	  -L$(MAINPATH)/pkg/util/net/http/http_client -lhttp_client_pkg \
	  -L$(MAINPATH)/pkg/util/archive/tar -ltar_pkg \
	  -L$(MAINPATH)/third_party/handy -lhandy \
	  -L$(MAINPATH)/third_party/libgo/build -llibgo \
	  -L/usr/local/lib `pkg-config --libs protobuf grpc++` \
	  -lc -lz -lpthread -ldl

# 目标结果
TARGET = xboard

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
clean:
	rm -f $(OBJS) $(TARGET)

# 遍历子目录执行make clean
cleansubdirs:
	$(foreach DIR, $(SUBDIRS), make -C $(DIR) clean;)

