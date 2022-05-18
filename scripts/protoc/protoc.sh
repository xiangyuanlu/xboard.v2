#!/bin/bash
protoc_path=$1
mkdir $protoc_path/build
cd  $protoc_path/build && CC=gcc CXX=g++ cmake ../cmake && make -j12