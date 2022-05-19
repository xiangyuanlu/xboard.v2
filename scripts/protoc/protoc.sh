#!/bin/bash
# protoc_path=$1
# mkdir $protoc_path/build
# cd  $protoc_path/build && CC=gcc CXX=g++ cmake ../cmake && make -j12

mkdir -p cmake/tools
cd cmake/tools && CC=gcc CXX=g++ cmake ../../third_party/protobuf/cmake && make -j12
