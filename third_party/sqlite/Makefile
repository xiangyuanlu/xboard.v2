# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

all:
	mkdir -p build/install; \
	cd build; \
	CC=$(CC) CFLAGS="$(CFLAGS)" ../configure --prefix=$(CURPATH)/build/install --enable-shared=yes; \
	make -j && make lib_install && $(STRIP) install/lib/libsqlite3.so*

clean:
	rm -rf build

