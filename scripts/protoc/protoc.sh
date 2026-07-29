#!/bin/bash
# protoc_path=$1
# mkdir $protoc_path/build
# cd  $protoc_path/build && CC=gcc CXX=g++ cmake ../cmake && make -j12

rm -rf cmake/tools
mkdir -p cmake/tools
cd cmake/tools && CC=gcc CXX=g++ cmake -Dprotobuf_WITH_ZLIB=OFF ../../third_party/protobuf/cmake && make -j12 protoc
