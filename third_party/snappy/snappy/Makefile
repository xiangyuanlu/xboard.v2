# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

all:
	mkdir -p build; \
	cd build; \
	cmake -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAINFILE) .. -DCMAKE_C_FLAGS="-Os" -DCMAKE_CXX_FLAGS="-Os" -DCMAKE_C_FLAGS_RELEASE="-s" -DCMAKE_CXX_FLAGS_RELEASE="-s" -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE=Release -DSNAPPY_BUILD_TESTS=OFF -DSNAPPY_BUILD_BENCHMARKS=OFF; \
	make -j

clean:
	rm -rf build

