#!/bin/sh

# 北向插件包打包工具，使用 ./packer.sh xxx 对xxx北向打包

if [ "$1" = "" ];then
echo 'no given north target to pack'
else
northTarget=$1
echo "pack target $northTarget"
targetPwd=`pwd`/../dist/package/$northTarget

cp $northTarget/configs/* $targetPwd
cd $targetPwd

# 自动更新打包时间 如果不需要则注释以下两行
date=`date "+%Y-%m-%d"`
sed -i 's/\("create_time": "\).*/\1'"$date"'"/g' mainfest.json

tar -cvf $northTarget.tar *
echo "package output path: $targetPwd/$northTarget.tar date: $date"
fi

