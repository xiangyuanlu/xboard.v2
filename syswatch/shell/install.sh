#!/bin/sh
#=================================================
# Description: xbroad,xweb的安装脚本
# Version: 0.1.0
# Author:
# Date: 2019/08/27
#=================================================

######## 传入参数检测 #########
case "$1" in
-i|--intall)
INSTALL="1"
;;
-h|--help)
HELP="1"
;;
-s|--start)
START="1"
;;
-v|--version)
VERSION="1"
;;
-u|--uninstall)
UNINSTALL="1"
;;
*)
# 未知参数
;;
esac
###############################
version="0.1.0"
hardware="unkown"
MODULE_PATH=/xbrother/app/xweb

installXweb(){
	echo "新建驱动文件上传临时目录..."
	[ -d /xbrother/data/driver_upload ] || mkdir -p /xbrother/data/driver_upload
	echo "新建驱动文件工作目录..."
	[ -d /xbrother/app/xtemplate/drivers ] || mkdir -p /xbrother/app/xtemplate/drivers
	echo "新建配置管理数据库目录..."
	[ -d /xbrother/app/xtemplate/cmdb ] || mkdir -p /xbrother/app/xtemplate/cmdb
	echo "新建授权文件存放目录..."
	[ -d /xbrother/app/license ] || mkdir -p  /xbrother/app/license
	[ -d /xbrother/app/xtemplate/crond ] || mkdir -p /xbrother/app/xtemplate/crond
	[ -d /xbrother/app/xtemplate/cmdb/json_drivers ] || mkdir -p /xbrother/app/xtemplate/cmdb/json_drivers
	[ -d /xbrother/data/log ] || mkdir -p  /xbrother/data/log
	if [ ! -e /usr/share/zoneinfo/posix/HongKong ]
	then 
	ln -sf /usr/share/zoneinfo/posix/Hongkong /etc/localtime
	fi
}

uninstallXweb(){
	rm -rf $MODULE_PATH
	if [ -e  /etc/init.d/S51setroute ]; then
       rm -rf /etc/init.d/S51setroute
    fi
}

uninstallXtsdb(){
	if [ -d /media/mmcblk0p1/xstdb ]; then
       rm -rf /media/mmcblk0p1/xstdb/*
    fi
}

#设置syswatch开机启动
normalInstallSyswatchAndXboard(){
	config="/etc/init.d/rcS"
	syswatchinfo=`cat $config|grep "init.sh"`
	#step1增加开机启动
	if [ "$syswatchinfo" = "" ];then
		echo '/xbrother/app/init.sh'>>$config
	fi
	#step 2增加到系统的软连接
	if [ ! -f "/bin/syswatch" ];then
		ln -s /xbrother/app/syswatch/syswatch  /bin/syswatch
	fi
	#step 2增加配置文件的软连接
	if [ ! -f "/etc/syswatch.ini" ];then
		ln -s /xbrother/app/syswatch/config.ini  /etc/syswatch.ini
	fi
	if [ -e /xbrother/app/fuser ]
	then 
	rm -rf /xbrother/app/fuser 
	fi
}

proInstallSyswatchAndXboard(){
	#开机自启
	
	cp /xbrother/app/syswatchService /etc/init.d
	systemctl enable syswatchService
	chmod 755 /etc/init.d/syswatchService
	#step 2增加到系统的软连接
	if [ ! -f "/bin/syswatch" ];then
		ln -s /xbrother/app/syswatch/syswatch  /bin/syswatch
	fi
	#step 2增加配置文件的软连接
	if [ ! -f "/etc/syswatch.ini" ];then
		ln -s /xbrother/app/syswatch/config.ini  /etc/syswatch.ini
	fi
	
	# #设置本地空间存储功能
	# sed -i 's/"useLocalStorage": false/"useLocalStorage": true/g' /xbrother/app/xboard.v2/config/tsdb.json 
	# 修改时间同步脚本
	 sed -i 's/\/usr\/bin\/ntpdate/\/usr\/sbin\/ntpdate/g' /xbrother/app/xtemplate/sync_time.sh

	if [ -e /xbrother/app/fuser ]
	then 
	mv /xbrother/app/fuser /usr/bin
	chmod 755 /usr/bin/fuser
	fi
	
}


stopService(){
	echo "停止服务......"
	/bin/syswatch -s
}

uninstallSyswatchAndXboard(){
	stopService
	if [ "$hardware" = "rainbowC02-PRO" ]; then
	systemctl disable syswatchService
	rm -rf /etc/init.d/syswatchService
 	fi		
	#config="/etc/init.d/rcS"
	#syswatchinfo=`cat $config|grep "init.sh"`
	#if [ "$syswatchinfo" != "" ];then
		#sed -i '/init.sh/d' $config
	#fi
	syswatconfiglink="/etc/syswatch.ini"
	#step 2增加配置文件的软连接
	if [ -f "$syswatconfiglink" ];then
		rm -rf  /etc/syswatch.ini
	fi
	syswatchlink="/bin/syswatch"
	#step 2增加配置文件的软连接
	if [ -f "$syswatchlink" ];then
		rm -rf $syswatchlink
	fi
	rm -rf /xbrother/app/xboard.v2
	rm -rf /xbrother/app/syswatch
	rm -rf /xbrother/app/xtemplate
	#rm -rf /xbrother/app/init.sh
	rm -rf /xbrother/app/install.sh
	rm -rf /xbrother/app/export_gpio.sh
	rm -rf /xbrother/app/init.sh
	rm -rf /xbrother/app/syswatchService
	rm -rf /xbrother/app/upgrade.sh
	rm -rf /xbrother/data/*
	rm -rf $MODULE_PATH
	sleep 5
	info=`ps -A|grep "syswatch"|awk '{print $1}'`
	if [ "$info" != "" ];then
		kill -9 $info
	fi
	tsdbFile=`find /media -name spot.csv | sed -e 's/spot.csv//g'`
	rm -rf "$tsdbFile" 
}

postInstall(){
	cpu_info=$(cat /proc/cpuinfo | grep Intel)
	if [[ "" != $cpu_info ]];then
	    echo " au02 amd64 platform, pathelf interpreter and rpath"
		patchelf --set-interpreter /lib/x86_64-linux-gnu/ld-linux-x86-64.so.2  /home/xbrother/app/xboard.v2/bin/xboard.v2
		patchelf --set-rpath       /home/xbrothe/app/xboard.v2/libs /home/xbrother/app/xboard.v2/bin/xboard.v2
	fi
}

install(){
	echo "安装开始......."
	getHardware
	if [ "$hardware" != "rainbowC02-PRO" ];then
	normalInstallSyswatchAndXboard
	else
	proInstallSyswatchAndXboard
	fi
	installXweb
	postInstall
	echo "安装完成开机重启倒计时5秒......"
    i=5
    while [ $i -ge 0 ]
    do
        printf "%d\r" "$i"
		let i-=1
        sleep 1
    done
	echo
    reboot
	#调用其它的安装脚本
}

uninstall(){
	echo "开始卸载......."
	getHardware
	uninstallSyswatchAndXboard
	#调用其它的脚本
	uninstallXweb
	uninstallXtsdb
	echo "卸载完成......."
}

start(){
	xbroadInfo=`ps -A|grep "xboard.v2"|awk '{print $1}'`
	if [ "$xbroadInfo" != "" ];then
		kill -9 $xbroadInfo
	fi

	xwebInfo=`ps -A|grep "xweb"|awk '{print $1}'`
	if [ "$xwebInfo" != "" ];then
		kill -9 $xwebInfo
	fi


	info=`ps aux|grep "syswatch"`
	if [ "$info" != "" ];then
		/bin/syswatch -p  /xbrother/app/syswatch/config.ini &
	fi
}

helpMess(){
echo " -i, --install 安装系统"
echo " -s, --start 启动"
echo " -h, --help 显示提示信息"
echo " -u, --uninstall 卸载系统"
echo " -v, --version 系统版本"
echo " -f, --fixport 修复凤凰端子扩展卡顺序"
}


versionMsg(){
	curPwd=$(pwd)
	if [ ! -f "${curPwd}/syswatch/config.ini" ];then
		echo "请先解压au安装包"
		return
	fi
	echo "************************************VERSION****************************************"
	getHardware
	au_version=`cat ${curPwd}/syswatch/config.ini |grep "environment"|awk -F "," 'NR==1{print $2}'|awk -F "=" '{print $2}'`
	product=`cat ${curPwd}/syswatch/config.ini |grep "environment"|awk -F "," 'NR==2{print $3}'|awk -F "=" '{print $2}'`

	echo "hardware:$hardware"
	echo "au_version:$au_version"
	echo "product:$product"
	echo "***********************************************************************************"
}

getHardware(){
	if [ -e /dev/i2c-5 ];then                                                                                                           
        hardware=rainbowC02-PRO                                                                                                 
	elif [ -e /dev/i2c-2  ];then 
		hardware=rainbowC02-PHX
	elif [ -e /dev/i2c-1  ] && [ ! -e /dev/i2c-0 ];then 
		hardware=FSU-AGO1
	else                      
        hardware=rainbowC02-RJ45
	fi
}

main(){
[[ "$INSTALL" == "1" ]] && install && return
[[ "$START" == "1" ]] && start && return
[[ "$UNINSTALL" == "1" ]] && uninstall && return
[[ "$HELP" == "1" ]] && helpMess && return
[[ "$VERSION" == "1" ]] && versionMsg && return
helpMess
}

main
