# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

ifeq ($(ENABLELIBGO), enable)
all:
	mkdir -p build; \
	cd build; \
	cmake .. -DBUILD_DYNAMIC=ON -DCMAKE_BUILD_TYPE=RELEASE; \
	make -j $(JOBS)
endif

clean:
	rm -rf build

