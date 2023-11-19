#!/bin/bash

PRODUCT=x86_64
OUTPUT_PATH=../../dist/libsys

if [ -n "$1" ];then
  PRODUCT=$1
fi

if [ -n "$2" ];then
  OUTPUT_PATH=$2/../../dist/libsys
fi

echo "=========> build libiconv start current:$PWD,output:$OUTPUT_PATH"

make clean && make distclean 

if [ -e ${OUTPUT_PATH} ];then
    rm -rf ${OUTPUT_PATH} 
fi

if [ "$PRODUCT" == "x86_64" ]; then
  echo "build libiconv for x86_64"
	./configure  --enable-static --enable-shared
else
   echo "build libiconv for armv" 
  ./configure --host=arm-linux CC=/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc --enable-shared --enable-static
fi

make
if [ ! -d  "${OUTPUT_PATH}" ];then
  mkdir -p  ${OUTPUT_PATH}
fi
cp lib/.libs/libiconv.so ${OUTPUT_PATH}/libiconv.so

echo "=========> build libiconv end"
