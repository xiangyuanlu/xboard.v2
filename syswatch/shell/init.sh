#!/bin/sh

sh /xbrother/app/export_gpio.sh &

if [ -f /xbrother/app/upgrade.tgz ]; then
	sh /xbrother/app/upgrade.sh
fi

install_syswatch_cron()
{
	[ -d /xbrother/app/xtemplate/crond ] || mkdir -p /xbrother/app/xtemplate/crond
	touch /xbrother/app/xtemplate/crond/root
	sed -i '/check_syswatch.sh/d' /xbrother/app/xtemplate/crond/root
	echo "0,15,30,45 * * * * /bin/sh /xbrother/app/check_syswatch.sh" >> /xbrother/app/xtemplate/crond/root
}

install_syswatch_cron
crond -c /xbrother/app/xtemplate/crond &

#start syswatch
count=`ps -ef | grep syswatch | grep -v "grep" | wc -l`
if [ $count == 0 ]; then
	/xbrother/app/syswatch/syswatch -p /xbrother/app/syswatch/config.ini &
fi

count=`ps -ef | grep Xmonit | grep -v "grep" | wc -l`
if [ $count == 0 ]; then
	/xbrother/app/xmonitSys/Xmonit &
fi

echo 1 > /sys/class/gpio/gpio173/value
echo 1 > /sys/class/gpio/gpio205/value
