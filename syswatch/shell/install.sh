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
MODULE_PATH=/home/xbrother/app/xweb

installXweb(){
	echo "新建驱动文件上传临时目录..."
	[ -d /home/xbrother/data/driver_upload ] || mkdir -p /home/xbrother/data/driver_upload
	echo "新建驱动文件工作目录..."
	[ -d /home/xbrother/app/xtemplate/drivers ] || mkdir -p /home/xbrother/app/xtemplate/drivers
	echo "新建配置管理数据库目录..."      
        [ -d /home/xbrother/app/xtemplate/cmdb ] || mkdir -p /home/xbrother/app/xtemplate/cmdb
	echo "新建授权文件存放目录..."
	[ -d /home/xbrother/app/license ] || mkdir -p  /home/xbrother/app/license
	[ -d /home/xbrother/app/xtemplate/crond ] || mkdir -p /home/xbrother/app/xtemplate/crond
	[ -d /home/xbrother/app/xtemplate/cmdb/json_drivers ] || mkdir -p /home/xbrother/app/xtemplate/cmdb/json_drivers
	[ -d /home/xbrother/data/log ] || mkdir -p  /home/xbrother/data/log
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
		echo 'sh /home/xbrother/app/init.sh'>>$config
	fi
	#step 2增加到系统的软连接
	if [ ! -d "/home/xbrother/app/syswatch" ];then
            mkdir -p /home/xbrother/app/syswatch
            echo "syswatch enter"
            cp -r /home/xbrother/syswatch/*  /home/xbrother/app/syswatch
        fi
        if [ ! -f "/bin/syswatch" ];then
		ln -s /home/xbrother/app/syswatch/syswatch  /bin/syswatch
                 echo "symlink"
	fi
	#step 2增加配置文件的软连接
	if [ ! -f "/etc/syswatch.ini" ];then
		ln -s /home/xbrother/app/syswatch/config.ini  /etc/syswatch.ini
	fi
	if [ -e /home/xbrother/app/fuser ]
	then 
	rm -rf /home/xbrother/app/fuser 
	fi
}

proInstallSyswatchAndXboard(){
	#开机自启
	cp -f /home/xbrother/syswatchService /home/xbrother/app
        cp /home/xbrother/app/syswatchService /etc/init.d
	#systemctl enable syswatchService
        
	chmod 755 /etc/init.d/syswatchService
        
	if [ ! -d "/home/xbrother/app/syswatch" ];then
            mkdir -p /home/xbrother/app/syswatch
            echo "syswatch enter"
            cp -r /home/xbrother/syswatch/*  /home/xbrother/app/syswatch
            echo "syswatch leave"
        fi
	echo "app 2 enter"                                              
        echo "sh /etc/init.d/syswatchService start" > /etc/init.d/S04xbrother
        chmod 777 /etc/init.d/S04xbrother
        echo "app 2 leave"
        #if [ -f "/etc/rc5.d/S102syswatchService" ];then
	#	chattr -i /etc/rc5.d/S102syswatchService
    #    rm -f /etc/rc5.d/S102syswatchService
	#fi
	#ln -s /etc/init.d/syswatchService /etc/rc5.d/S102syswatchService
	#step 2增加到系统的软连接
	if [ ! -f "/bin/syswatch" ];then
                echo "syswatch 12"
		ln -s /home/xbrother/app/syswatch/syswatch  /bin/syswatch
                echo "syswatch symbolic"
	fi
	#step 2增加配置文件的软连接
	if [ ! -f "/etc/syswatch.ini" ];then
		ln -s /home/xbrother/app/syswatch/config.ini  /etc/syswatch.ini
	fi
	
	# #设置本地空间存储功能
	# sed -i 's/"useLocalStorage": false/"useLocalStorage": true/g' /home/xbrother/app/xboard.v2/config/tsdb.json 
	# 修改时间同步脚本
	 
        [ -d /home/xbrother/app/xtemplate ] || mkdir -p /home/xbrother/app/xtemplate
	cp -r /home/xbrother/xtemplate/* /home/xbrother/app/xtemplate
        sed -i 's/\/usr\/bin\/ntpdate/\/usr\/sbin\/ntpdate/g' /home/xbrother/app/xtemplate/sync_time.sh

	if [ -e /home/xbrother/app/fuser ]
	then 
	mv /home/xbrother/app/fuser /usr/bin
	chmod 755 /usr/bin/fuser
	fi
	
}


stopService(){
	echo "停止服务......"
       LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib:/lib	/bin/syswatch -s
}

uninstallSyswatchAndXboard(){
	stopService
	#systemctl disable syswatchService
         sh /etc/init.d/syswatchService stop
	#chattr -i /etc/init.d/syswatchService
	rm -f /etc/init.d/syswatchService
	#config="/etc/init.d/rcS"
	#syswatchinfo=`cat $config|grep "init.sh"`
	#if [ "$syswatchinfo" != "" ];then
		#sed -i '/init.sh/d' $config
	#fi
	syswatconfiglink="/etc/syswatch.ini"
	#step 2增加配置文件的软连接
	if [ -f "$syswatconfiglink" ];then
		#chattr -i /etc/syswatch.ini
		rm -f  /etc/syswatch.ini
	fi
	syswatchlink="/bin/syswatch"
	#step 2增加配置文件的软连接
	if [ -f "$syswatchlink" ];then
		#chattr -i $syswatchlink
		rm -f $syswatchlink
	fi
	rm -rf /home/xbrother/app/xboard.v2
	rm -rf /home/xbrother/app/syswatch
	rm -rf /home/xbrother/app/xwatchdog
	rm -rf /home/xbrother/app/xtemplate
	#rm -rf /home/xbrother/app/init.sh
	rm -rf /home/xbrother/app/install.sh
	rm -rf /home/xbrother/app/export_gpio.sh
	rm -rf /home/xbrother/app/init.sh
	rm -rf /home/xbrother/app/syswatchService
	rm -rf /home/xbrother/app/upgrade.sh
	rm -rf /home/xbrother/data/*
	rm -rf $MODULE_PATH
	sleep 5
	info=`ps -A|grep "syswatch"|awk '{print $1}'`
	if [ "$info" != "" ];then
		kill -9 $info
	fi
	tsdbFile=`find /media -name spot.csv | sed -e 's/spot.csv//g'`
	rm -rf "$tsdbFile" 
}

install(){
	echo "安装开始......."
	#chattr -i /etc
	#chattr -i /bin
	#chattr -i /etc/init.d
	#chattr -i /etc/init.d/rcS
	#chattr -i /etc/rc3.d/
	#chattr -i /etc/rc5.d
	#chattr -i /home
	#chattr -i /usr/share/
	if [ -f "/etc/init.d/supervisord" ];then
		#chattr -i /etc/init.d/supervisord
		rm -f /etc/init.d/supervisord
	fi
	getHardware
	if [ "$hardware" != "rainbowC02-PRO" ];then
	proInstallSyswatchAndXboard
	else
	proInstallSyswatchAndXboard
	fi
	if [ -f "/home/xbrother/app/sysLibs.tar.gz" ];then
    		 tar -zxf /home/xbrother/app/sysLibs.tar.gz
    		rm -f /home/xbrother/app/sysLibs.tar.gz
    	fi
	if [ ! -f "/usr/share/zoneinfo/posix/Hongkong" ];then
		if [ ! -d "/usr/share/zoneinfo/posix" ];then
			mkdir -p /usr/share/zoneinfo/posix
		fi
		if [ -f "/usr/lib/python2.7/site-packages/pytz/zoneinfo/Hongkong" ];then
			cp -f /usr/lib/python2.7/site-packages/pytz/zoneinfo/Hongkong /usr/share/zoneinfo/posix
		else
			cp -f /home/xbrother/app/Hongkong /usr/share/zoneinfo/posix
		fi
		chmod +r /usr/share/zoneinfo/posix/Hongkong
    fi
	installXweb
	if [ ! -d "/opt/data/glusterfsdata/mount/xboard/libsystem_embedded" ];then
		mkdir -p /opt/data/glusterfsdata/mount/xboard/libsystem_embedded
	fi
	cp -rP /home/xbrother/app/lib/ld-linux-armhf.so.3 /opt/data/glusterfsdata/mount/xboard/libsystem_embedded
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
	#chattr -i /etc
	#chattr -i /bin
	#chattr -i /etc/init.d
	#chattr -i /etc/init.d/rcS
	getHardware
	uninstallSyswatchAndXboard
	#调用其它的脚本
	uninstallXweb
	uninstallXtsdb
	rm -rf /home/xbrother/app/lib
	rm -rf /home/xbrother/app/usr/
        rm -f /etc/init.d/S04xbrother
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

	xwatchdog=`ps -A|grep "xwatchdog"|awk '{print $1}'`
	if [ "$xwatchdog" != "" ];then
		kill -9 $xwatchdog
	fi

	info=`ps aux|grep "syswatch"`
	if [ "$info" != "" ];then
	  LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib   /bin/syswatch -p  /home/xbrother/app/syswatch/config.ini &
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
		hardware=FSU-FSU01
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
