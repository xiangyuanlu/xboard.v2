# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

all:
	mkdir -p build; \
	cd build; \
	cmake .. -DBUILD_DYNAMIC=ON -DCMAKE_BUILD_TYPE=RELEASE; \
	make -j

clean:
	rm -rf build

