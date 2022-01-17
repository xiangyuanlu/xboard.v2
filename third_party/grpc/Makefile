# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

all:
	mkdir -p cmake/build/install; \
	cd cmake/build; \
	cmake ../.. -DgRPC_INSTALL=ON -DCMAKE_INSTALL_PREFIX=$(CURPATH)/cmake/build/install -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE=Release -DgRPC_BUILD_TESTS=OFF; \
	make -j && make install

clean:
	rm -rf cmake/build

