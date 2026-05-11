#!/bin/sh

sh /xbrother/app/export_gpio.sh &

if [ -f /xbrother/app/upgrade.tgz ]; then
	sh /xbrother/app/upgrade.sh
fi

crond -c /xbrother/app/xtemplate/crond &

#start syswatch
count=`ps -ef | grep syswatch | grep -v "grep" | wc -l`
if [ $count == 0 ]; then
	export LD_LIBRARY_PATH=/lib/arm-linux-gnueabi:/usr/lib/arm-linux-gnueabi:${LD_LIBRARY_PATH}
	/xbrother/app/syswatch/syswatch -p /xbrother/app/syswatch/config.ini &
fi

count=`ps -ef | grep Xmonit | grep -v "grep" | wc -l`
if [ $count == 0 ]; then
	/xbrother/app/xmonitSys/Xmonit &
fi

echo 1 > /sys/class/gpio/gpio173/value
echo 1 > /sys/class/gpio/gpio205/value