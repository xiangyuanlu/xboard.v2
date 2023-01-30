#!/bin/sh

if [ "$1" = "" ];then
echo 'no given north target to pack'
else
northTarget=$1
echo "pack target $northTarget"
targetPwd=`pwd`/../dist/package/$northTarget
cp $northTarget/configs/* $targetPwd
cd $targetPwd
tar -cvf $northTarget.tar *
echo "package output path: $targetPwd/$northTarget.tar"
fi

