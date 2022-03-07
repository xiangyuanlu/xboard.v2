# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

all:
	mkdir -p cmake/tools; \
	cd cmake/tools; \
	cmake ../..;
	cd cmake/tools; \
	if [ "$(ENABLEGRPC)" = "enable" ]; then \
		make -j $(JOBS) protoc grpc_cpp_plugin; \
	else \
		make -j $(JOBS) protoc; \
	fi;
	mkdir -p cmake/build/install; \
	cd cmake/build; \
	CC=$(CC) CXX=$(CXX) cmake ../.. -DCMAKE_C_FLAGS="-Os" -DCMAKE_CXX_FLAGS="-Os" -DCMAKE_C_FLAGS_RELEASE="-s" -DCMAKE_CXX_FLAGS_RELEASE="-s" -DgRPC_INSTALL=ON -DCMAKE_INSTALL_PREFIX=$(CURPATH)/cmake/build/install -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE=Release;
	cd cmake/build; \
	if [ "$(ENABLEGRPC)" = "enable" ]; then \
		make -j $(JOBS) && make install; \
	else \
		make -j $(JOBS) libprotobuf; \
	fi;

clean:
	rm -rf cmake/build cmake/tools

