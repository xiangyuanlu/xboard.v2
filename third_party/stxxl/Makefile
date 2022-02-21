# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

all:
	mkdir -p build/install; \
	cd build; \
	cmake -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAINFILE) .. -DCMAKE_C_FLAGS="-Os" -DCMAKE_CXX_FLAGS="-Os" -DCMAKE_C_FLAGS_RELEASE="-s" -DCMAKE_CXX_FLAGS_RELEASE="-s" -DCMAKE_INSTALL_PREFIX=$(CURPATH)/build/install -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE=Release -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF; \
	make -j && make install

clean:
	rm -rf build

