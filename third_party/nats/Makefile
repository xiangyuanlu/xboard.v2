
# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

all:
	mkdir build;\
    cd build;\
    cmake ..;\
	make -j10;

clean:
	rm -rf build 