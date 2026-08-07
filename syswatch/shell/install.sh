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
	cp /xbrother/app/xweb/ntpdate /usr/sbin
	chmod +x /usr/sbin/ntpdate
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

uninstallBackup(){
	if [ -d /opt/data/backup ]; then
       rm -rf /opt/data/backup
    fi
}

uninstallBreakCache(){
	rm -rf /opt/data/breakCache
	rm -rf /media/mmcblk0p1/breakCache
	rm -rf /media/mmcblk1p1/breakCache
}

addEnv(){
	if grep -q "LD_LIBRARY_PATH" ~/.bashrc;then
		sed -i '/LD_LIBRARY_PATH/d' ~/.bashrc
	fi
	echo "export LD_LIBRARY_PATH=/lib/arm-linux-gnueabi:\$LD_LIBRARY_PATH" >> ~/.bashrc
	echo "LD_LIBRARY_PATH 已经添加到 .bashrc 文件中"
}

#设置syswatch开机启动
normalInstallSyswatchAndXboard(){
	config="/etc/init.d/rcS"
	syswatchinfo=`cat $config|grep "init.sh"`
	addEnv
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

# 目标限制值
TARGET_LIMIT=10240

# 函数：检查并设置限制
check_and_set_limit() {
    # 获取当前openfiles限制值
    CURRENT_LIMIT=$(ulimit -n 2>/dev/null)

    # 临时设置（仅在当前会话生效）
    if [ "$CURRENT_LIMIT" != "unlimited" ] && [ "$CURRENT_LIMIT" -lt $TARGET_LIMIT ]; then
        echo "当前打开文件数限制为 $CURRENT_LIMIT，正在临时设置为 $TARGET_LIMIT..."
        ulimit -n $TARGET_LIMIT || echo "警告：临时设置失败，可能需要更高权限"
    fi

    # 永久设置（需要root权限）
    if [ "$(id -u)" -eq 0 ]; then
        echo "正在配置永久生效设置..."
        
        # 1. 配置limits文件
        LIMITS_FILE="/etc/security/limits.d/99-openfiles.conf"
        echo "正在更新 $LIMITS_FILE"
        cat > $LIMITS_FILE <<EOF
* soft nofile $TARGET_LIMIT
* hard nofile $TARGET_LIMIT
root soft nofile $TARGET_LIMIT
root hard nofile $TARGET_LIMIT
EOF

        # 2. 处理systemd系统配置
        if [ -d /run/systemd/system ]; then
            echo "检测到systemd环境，更新系统配置..."
			sudo tee -a /etc/systemd/system.conf <<EOF
DefaultLimitNOFILE=$TARGTARGET_LIMITET
EOF
			sudo systemctl daemon-reload
        fi

        # 3. 系统级设置
        echo "更新系统级限制..."
        sysctl -w fs.file-max=$TARGET_LIMIT 2>/dev/null
        echo "fs.file-max = $TARGET_LIMIT" > /etc/sysctl.d/99-file-max.conf
		sysctl -p /etc/sysctl.d/99-file-max.conf
    else
        echo "注意：永久设置需要root权限，请使用sudo执行本脚本"
    fi
}

proInstallSyswatchAndXboard(){
	#开机自启
	
	cp /xbrother/app/syswatchService /etc/init.d
	/lib/systemd/systemd-sysv-install enable syswatchService
	chmod 755 /etc/init.d/syswatchService
	addEnv
	#step 2增加到系统的软连接
	if [ ! -f "/bin/syswatch" ];then
		ln -s /xbrother/app/syswatch/syswatch  /bin/syswatch
	fi
	#step 2增加配置文件的软连接
	if [ ! -f "/etc/syswatch.ini" ];then
		ln -s /xbrother/app/syswatch/config.ini  /etc/syswatch.ini
	fi
	
	cp /xbrother/app/xmonit /etc/init.d
	systemctl enable xmonit
	chmod 755 /etc/init.d/xmonit

	check_and_set_limit
	# 验证结果
	echo -e "\n验证当前配置："
	echo "当前会话限制: $(ulimit -n 2>/dev/null || echo '获取失败')"
	if [ -f /proc/sys/fs/file-max ]; then
    	echo "系统级限制: $(cat /proc/sys/fs/file-max)"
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
	/lib/systemd/systemd-sysv-install disable syswatchService
	rm -rf /etc/init.d/syswatchService
	systemctl disable xmonit
	rm -rf /etc/init.d/xmonit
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
	rm -rf /xbrother/app/xwatchdog
	rm -rf /xbrother/app/xtemplate
	#rm -rf /xbrother/app/init.sh
	rm -rf /xbrother/app/install.sh
	rm -rf /xbrother/app/export_gpio.sh
	rm -rf /xbrother/app/init.sh
	rm -rf /xbrother/app/syswatchService
	rm -rf /xbrother/app/xmonit
	rm -rf /xbrother/app/xmonitSys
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
	info=`ps -A|grep "xmonit"|awk '{print $1}'`
	if [ "$info" != "" ];then
		kill -9 $info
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
	echo "安装完成开机重启倒计时5秒......"
    i=5
    while [ $i -ge 0 ]
    do
        printf "%d\r" "$i"
		i=$(($i-1))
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
	uninstallBackup
	uninstallBreakCache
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
if [ "$INSTALL" = "1" ]; then
    install
elif [ "$START" = "1" ]; then
    start
elif [ "$UNINSTALL" = "1" ]; then
    uninstall
elif [ "$HELP" = "1" ]; then
    helpMess
elif [ "$VERSION" = "1" ]; then
    versionMsg 
fi
}

main
