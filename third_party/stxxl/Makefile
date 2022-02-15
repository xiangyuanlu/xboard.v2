# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

all:
	mkdir -p build; \
	cd build; \
	cmake .. -DCMAKE_INSTALL_PREFIX=$(CURPATH)/build/install -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE=Release -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF; \
	make -j && make install

clean:
	rm -rf build

