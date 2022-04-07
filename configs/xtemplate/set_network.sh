#! /bin/sh

ETH_TYPE=$1
eth0configIP=`grep address /etc/network/interfaces | sed -n '1p'|awk '{print $2}'`
eth1configIP=`grep address /etc/network/interfaces | sed -n '2p'|awk '{print $2}'`

eth0cfgnetmask=`grep netmask /etc/network/interfaces | sed -n '1p'|awk '{print $2}'`
eth1cfgnetmask=`grep netmask /etc/network/interfaces | sed -n '2p'|awk '{print $2}'`

eth0cfggateway=`grep gateway /etc/network/interfaces | sed -n '1p'|awk '{print $2}'`
eth1cfggateway=`grep gateway /etc/network/interfaces | sed -n '2p'|awk '{print $2}'`

eth0oldgateway=`grep gateway /tmp/interfaces | sed -n '1p'|awk '{print $2}'`
eth1oldgateway=`grep gateway /tmp/interfaces | sed -n '2p'|awk '{print $2}'`



if [ "$ETH_TYPE" == "eth0" ];then
    /sbin/ifconfig eth0 $eth0configIP netmask $eth0cfgnetmask
    if [ "$eth0cfggateway" != "$eth0oldgateway" ];then
        /sbin/route add default gw $eth0cfggateway dev eth0
        /sbin/route del default gw $eth0oldgateway
    else
        [ x`/sbin/route -n | grep $eth0cfggateway | awk '{print $1}'` != x ] || /sbin/route add default gw $eth0cfggateway dev eth0
    fi

else
    /sbin/ifconfig eth1 $eth1configIP netmask $eth1cfgnetmask
    if [ "$eth1cfggateway" != "$eth1oldgateway" ];then
        /sbin/route add default gw $eth1cfggateway dev eth1
        /sbin/route del default gw $eth1oldgateway
    else
        /sbin/route add default gw $eth1cfggateway dev eth1
    fi
fi

