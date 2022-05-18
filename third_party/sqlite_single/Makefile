# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

CONFIGUREARGS = --prefix=$(CURPATH)/build/install --enable-shared=yes
ifeq ($(SQLITEHOST), arm-linux)
	CONFIGUREARGS += --host=arm-linux
endif

all:
	mkdir -p build/install; \
	cd build; \
	CC=$(CC) CFLAGS="$(CFLAGS)" ../configure $(CONFIGUREARGS); \
	make -j $(JOBS) && make lib_install;
	$(STRIP) build/install/lib/libsqlite3.so*

clean:
	rm -rf build

