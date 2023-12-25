#!/bin/bash

PLATFORM=x86_64
OUTPUT_PATH=../../dist/libsys
STRIP=/usr/bin/x86_64-linux-gnu-strip

if [ -n "$1" ];then
  PLATFORM=$1
fi

if [ -n "$2" ];then
  OUTPUT_PATH=$2/../../dist/libsys
fi

echo "==> build libiconv start current:$PWD,arch:$PLATFORM,output:$OUTPUT_PATH"

make clean && make distclean > /dev/null 2>&1

if [ -d ${OUTPUT_PATH} ];then
    rm -rf ${OUTPUT_PATH} 
fi

if [ "$PLATFORM" == "x86_64" ]; then
  echo "build libiconv for x86_64"
	./configure  --enable-static --enable-shared CFLAGS=" -O3 -s"
elif [ "$PLATFORM" == "armv5" ] || [ "$PLATFORM" == "armv32" ]; then
  echo "build libiconv for armv5"
	./configure  --host=arm-linux CC=/usr/local/sdk-xbm/bin/arm-linux-gcc --enable-shared --enable-static CFLAGS=" -O3 -s"
  OUTPUT_PATH=../../dist/libs
  STRIP=/usr/local/sdk-xbm/bin/arm-linux-strip
elif [ "$PLATFORM" == "arm64" ]; then
   echo "build libiconv for arm64" 
  ./configure --host=aarch64-linux CC=/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc --enable-shared --enable-static CFLAGS=" -O3 -s"
  OUTPUT_PATH=../../dist/libs
  STRIP=/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-strip
else
   echo "build libiconv for armv7" 
  ./configure --host=arm-linux CC=/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc --enable-shared --enable-static CFLAGS=" -O3 -s"
  STRIP=/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-strip
fi

make
if [ ! -d  "${OUTPUT_PATH}" ];then
  mkdir -p  ${OUTPUT_PATH}
fi
${STRIP} lib/.libs/libiconv.so.2.6.1

if [ "$PLATFORM" == "armv5" ] || [ "$PLATFORM" == "arm32" ]  || [ "$PLATFORM" == "arm64" ]; then
  cp -rf lib/.libs/libiconv.so.2.6.1 ${OUTPUT_PATH}/libiconv.so.2
else 
  cp -rf lib/.libs/libiconv.so.2.6.1 ${OUTPUT_PATH}/libiconv.so
fi

make clean && make distclean > /dev/null 2>&1

echo "==> build libiconv end"
