#!/bin/sh

# 北向插件包打包工具，使用 ./packer.sh xxxnorth xxxarch 对xxx北向打包
#ps 需要先编译动态库

targetArch=armv5
if [ "$1" = "" ];then
echo 'no given north target to pack'
else
if [ "$2" != "" ];then
targetArch=$2
fi
northTarget=$1
echo "pack target $northTarget"
# dist/package/xxxnorth
targetPwd=`pwd`/../dist/package/$northTarget

cp $northTarget/configs/* $targetPwd
cd $targetPwd
# 获取版本
version=`cat mainfest.json |grep version |awk -F "\"" '{print $4}'`
packageName=${northTarget}_${version}.tar
# 自动更新打包时间 如果不需要则注释以下两行
date=`date "+%Y-%m-%d"`
sed -i 's/\("create_time": "\).*/\1'"$date"'"/g' mainfest.json

mkdir -p ${targetArch}
mv `ls -l|grep -v "^d" |awk '{print$9}' |grep -v "lib\|.tar" |xargs` ${targetArch}
cp lib* ${targetArch}

tar -cvf $packageName ${targetArch}
echo "package output path: $targetPwd/$packageName date: $date"
fi

