#!/bin/sh

# B接口插件包打包工具，使用 ./packer.sh xxxnorth xxxarch 对xxx北向打包
# ps:需要先编译动态库

targetArch=armv5
targetFront=north_interface_plugin_BNorth
if [ -z "$1" ];then
    echo "1.compile your library first"
    echo "2.use ./bnorth_packer.sh <targetNorth> <targetArch> <targetFrontend> in the directory of AU02"
    exit 1
else
    if [ "$2" != "" ];then
        targetArch=$2
    fi
        if [ "$3" != "" ];then
    targetFront=$3
    fi
northTarget=$1
echo "pack target north: $northTarget arch: $targetArch frontend: $targetFront"
# dist/package/xxxnorth/xxxarch
targetPwd=`pwd`/../../dist/package/${northTarget}/${targetArch}
mkdir -p $targetPwd
# 复制配置文件
cp -r $northTarget/configs/* $targetPwd
# 复制安装脚本
cp ../../build/north/bnorth/scripts/install_required $targetPwd
# 复制前端包
cp -r ../../../../xweb/web_frontend/$targetFront $targetPwd
# 复制依赖库
# cp ../../build/_deps/uchardet-build/src/libuchardet.so.0.0.6 $targetPwd/libuchardet.so.0
# cp ../../build/_deps/fineftp-build/fineftp-server/libfineftp-serverd.so.1.3.4 $targetPwd/libfineftp-serverd.so.1

cd $targetPwd
# 获取版本
version=`cat mainfest.json |grep version |awk -F "\"" '{print $4}'`
packageName=${northTarget}_${version}.tar
# 自动更新打包时间 如果不需要则注释以下两行
date=`date "+%Y-%m-%d"`
sed -i 's/\("createTime": "\).*/\1'"$date"'"/g' mainfest.json
sed -i "s/@TIMESTAMP@/$(date +%s)/g" desc.json

cd ../

cp libs/* ${targetArch}

tar -cvf $packageName ${targetArch}
echo "package output path: $targetPwd/$packageName date: $date"
fi

