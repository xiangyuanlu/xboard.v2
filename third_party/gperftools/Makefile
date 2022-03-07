# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

ifeq ($(ENABLETCMALLOC), enable)
all:
	./autogen.sh; \
	mkdir -p build/intall; \
	cd build; \
	CC=$(CC) CFLAGS="$(CFLAGS)" CXX=$(CXX) CXXFLAGS="$(CXXFLAGS)" ../configure --prefix=$(CURPATH)/build/install --disable-cpu-profiler --disable-heap-profiler --disable-heap-checker --enable-minimal --disable-dependency-tracking --disable-debugalloc; \
	make -j $(JOBS) && make install
	$(STRIP) build/install/lib/lib*.so*
endif

clean:
	rm -rf build

