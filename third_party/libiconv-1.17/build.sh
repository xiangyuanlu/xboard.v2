#!/bin/bash
set -euo pipefail

PLATFORM=x86_64
CC_PATH=${3:-}
## 后续 系统库和程序插件应该分离
##编译
COMPILE_OUTPUT_PATH=../../dist/libsys
##运行
RUN_OUTPUT_PATH=../../dist/libs

if [ -n "${1:-}" ];then
  PLATFORM=$1
fi

if [ -n "${2:-}" ];then
  COMPILE_OUTPUT_PATH=$2/../../dist/libsys
  RUN_OUTPUT_PATH=$2/../../dist/libs
fi

echo "=========> build libiconv start current:$PWD,output:$RUN_OUTPUT_PATH"

make clean > /dev/null 2>&1 || true
make distclean > /dev/null 2>&1 || true

if [ -e "${COMPILE_OUTPUT_PATH}" ];then
    rm -rf "${COMPILE_OUTPUT_PATH}"
fi

if [ "$PLATFORM" == "x86_64" ]; then
  echo "build libiconv for x86_64"
  CC="${CC_PATH:-cc}" ./configure --enable-static --enable-shared
elif [ "$PLATFORM" == "armv5" ] || [ "$PLATFORM" == "armv32" ]; then
  echo "build libiconv for armv5"
  CC="${CC_PATH:-/usr/local/sdk-xbm/bin/arm-linux-gcc}" \
    ./configure --host=arm-linux --enable-shared --enable-static
elif [ "$PLATFORM" == "arm64" ]; then
  echo "build libiconv for arm64"
  CC="${CC_PATH:-/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc}" \
    ./configure --host=aarch64-linux --enable-shared --enable-static
else
  echo "build libiconv for armv7"
  CC="${CC_PATH:-/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc}" \
    ./configure --host=arm-linux --enable-shared --enable-static
fi

make

##编译
if [ ! -d "${COMPILE_OUTPUT_PATH}" ];then
  mkdir -p "${COMPILE_OUTPUT_PATH}"
fi
cp -rf lib/.libs/libiconv.so.2.6.1 "${COMPILE_OUTPUT_PATH}/libiconv.so.2"
ln -snf "${COMPILE_OUTPUT_PATH}/libiconv.so.2" "${COMPILE_OUTPUT_PATH}/libiconv.so"

##运行
if [ ! -d "${RUN_OUTPUT_PATH}" ];then
    mkdir -p "${RUN_OUTPUT_PATH}"
fi
cp -rf lib/.libs/libiconv.so.2.6.1 "${RUN_OUTPUT_PATH}/libiconv.so.2"
CUR_PATH=$(pwd)
cd "${RUN_OUTPUT_PATH}"
ln -snf libiconv.so.2 libiconv.so

cd "$CUR_PATH"
make clean > /dev/null 2>&1 || true
make distclean > /dev/null 2>&1 || true

echo "=========> build libiconv end"
