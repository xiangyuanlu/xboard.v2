#!/bin/bash

PLATFORM=x86_64
OUTPUT_PATH=../../dist/libsys

 if [ -n "$1" ];then
   PLATFORM=$1
fi

if [ -n "$2" ];then
  OUTPUT_PATH=$2/../../dist/libsys
fi

echo "==> build libiconv start current:$PWD,arch:$PLATFORM,output:$OUTPUT_PATH"

make clean && make distclean 

if [ -d ${OUTPUT_PATH} ];then
    rm -rf ${OUTPUT_PATH} 
fi

if [ "$PLATFORM" == "x86_64" ]; then
  echo "build libiconv for x86_64"
	./configure  --enable-static --enable-shared
elif [ "$PLATFORM" == "arm64" ]; then
   echo "build libiconv for arm64" 
  ./configure --host=aarch64-linux CC=/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc --enable-shared --enable-static
else
   echo "build libiconv for armv5/v7" 
  ./configure --host=arm-linux CC=/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc --enable-shared --enable-static
fi

make
if [ ! -d  "${OUTPUT_PATH}" ];then
  mkdir -p  ${OUTPUT_PATH}
fi
cp -f lib/.libs/libiconv.so ${OUTPUT_PATH}/libiconv.so

make clean && make distclean

echo "==> build libiconv end"
