#!/bin/bash

PLATFORM=x86_64
## 后续 系统库和程序插件应该分离
##编译
COMPILE_OUTPUT_PATH=../../dist/libsys
##运行
RUN_OUTPUT_PATH=../../dist/libs

if [ -n "$1" ];then
  PLATFORM=$1
fi

if [ -n "$2" ];then
  COMPILE_OUTPUT_PATH=$2/../../dist/libsys
  RUN_OUTPUT_PATH=$2/../../dist/libs
fi

echo "==> build libiconv start current:$PWD,arch:$PLATFORM,output:$OUTPUT_PATH"

make clean && make distclean > /dev/null 2>&1

if [ -d ${OUTPUT_PATH} ];then
    rm -rf ${OUTPUT_PATH} 
fi

if [ "$PLATFORM" == "x86_64" ]; then
  echo "build libiconv for x86_64"
	./configure  --enable-static --enable-shared
elif [ "$PLATFORM" == "arm64" ]; then
   echo "build libiconv for arm64" 
  ./configure --host=aarch64-linux CC=/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc --enable-shared --enable-static
elif [ "$PLATFORM" == "armv5" ]; then
  echo "build libiconv for armv5"
	./configure  --host=arm-linux CC=/usr/local/sdk-xbm/bin/arm-linux-gcc --enable-shared --enable-static
elif [ "$PLATFORM" == "arm64" ]; then
   echo "build libiconv for arm64" 
  ./configure --host=aarch64-linux CC=/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc --enable-shared --enable-static
else
   echo "build libiconv for armv7" 
  ./configure --host=arm-linux CC=/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc --enable-shared --enable-static
fi

make

##编译
if [ ! -d  "${COMPILE_OUTPUT_PATH}" ];then
  mkdir -p  ${COMPILE_OUTPUT_PATH}
fi
cp -rf lib/.libs/libiconv.so.2.6.1 ${COMPILE_OUTPUT_PATH}/libiconv.so.2
ln -snf ${COMPILE_OUTPUT_PATH}/libiconv.so.2 ${COMPILE_OUTPUT_PATH}/libiconv.so


if [ "$PLATFORM" == "armv5" ]; then
  cp -rf lib/.libs/libiconv.so.2.6.1 ${OUTPUT_PATH}/libiconv.so.2
else 
  cp -rf lib/.libs/libiconv.so.2.6.1 ${OUTPUT_PATH}/libiconv.so
fi
cp -rf lib/.libs/libiconv.so.2.6.1 ${RUN_OUTPUT_PATH}/libiconv.so.2
CUR_PATH=$(pwd)
cd ${RUN_OUTPUT_PATH}
ln -snf libiconv.so.2 libiconv.so

cd $CUR_PATH
make clean && make distclean > /dev/null 2>&1

echo "==> build libiconv end"
