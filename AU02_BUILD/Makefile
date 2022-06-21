VERSION=V300R004C00B309
PACKAGE=ARM-${VERSION}_AU.tar.gz
MD5=ARM-${VERSION}_AU.md5
time=$(shell date +%s )
COMPLIER_PATH=/usr/local/sdk-xbm
C_COMPLIER_PATH=/usr/local/sdk-xbm/bin/arm-linux-gcc
CXX_COMPLIER_PATH=/usr/local/sdk-xbm/bin/arm-linux-g++
XBOARD_SOURCE_PATH=$(shell pwd)/..
SYSWATCH_SOURCE_PATH=$(shell pwd)/../syswatch
DIST=dist

GOPATH=`pwd`/go

.PHONY: clean syswatch-arm xweb-arm xboard-arm 

armv5: prepare xboard-armv5  syswatch-armv5 xweb-armv5 
	VERSION=${VERSION}
	sed -i "s/AU_VERSION=.*,/AU_VERSION=${VERSION},/g" ${DIST}/syswatch/config.ini
	sed -i "s/version=.*$$/version=${VERSION}/g" ${DIST}/syswatch/config.ini
	sed -i "s/@TIMESTAMP@/${time}/g" ${DIST}/xboard.v2/config/*
	sed -i "s/@TIMESTAMP@/${time}/g" ${DIST}/xtemplate/agents.json
	sed -i "s#MAINPATH=#MAINPATH=/xbrother/app/xboard.v2#g" ${DIST}/xboard.v2/bin/xboardConsole
	#sed -i "s/ARM-.*_AU/ARM-${VERSION}_AU/g" up.cli
	chmod a+x ${DIST}/init.sh
	chmod a+x ${DIST}/install.sh
	chmod a+x ${DIST}/export_gpio.sh
	chmod a+x ${DIST}/xboard.v2/bin/xboardConsole
	cd ${DIST}; tar -czvf ${PACKAGE} init.sh install.sh  upgrade.sh export_gpio.sh syswatch xtemplate xweb xboard.v2
	cd ${DIST}; md5sum ${PACKAGE} | awk '{print $$1}' > ${MD5}
xboard-armv5:
	/bin/cmake .. --no-warn-unused-cli -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=TRUE -DCMAKE_BUILD_TYPE:STRING=Release -DCMAKE_C_COMPILER:FILEPATH=${C_COMPLIER_PATH} -DCMAKE_CXX_COMPILER:FILEPATH=${CXX_COMPLIER_PATH} -H${XBOARD_SOURCE_PATH} -B${XBOARD_SOURCE_PATH}/build -G "Unix Makefiles"
	cd ../build; make -j16
	mkdir -p ${DIST}/xboard.v2
	mkdir -p ${DIST}/xboard.v2/config
	mkdir -p ${DIST}/xtemplate
	mkdir -p ${DIST}/xtemplate/dbs/sqlite
	mkdir -p ${DIST}/xtemplate/dbs/queue
	mkdir -p ${DIST}/xtemplate/plugins
	cp -rf ../dist/bin ${DIST}/xboard.v2
	cp -rf ../dist/libs ${DIST}/xboard.v2
	cp -rf ../configs/*.json ${DIST}/xboard.v2/config
	cp -rf ../dist/plugins/* ${DIST}/xtemplate/plugins
	cp -rf ../init/xboardConsole ${DIST}/xboard.v2/bin
	${COMPLIER_PATH}/bin/arm-xbrother-linux-gnueabi-strip ${DIST}/xtemplate/plugins/*
	cp -rf ../configs/xtemplate ${DIST}
	cp -rf ${DIST}/xboard.v2/config/agents.json ${DIST}/xtemplate/
	cp -rf ${DIST}/xtemplate/drivers/zh-CN/2_5_14_1_1_1_2.xlsx ${DIST}/xtemplate/drivers
	cp -rf ${DIST}/xtemplate/drivers/zh-CN/2_3_1_1_1_16_2.xlsx ${DIST}/xtemplate/drivers
	cp -rf ${DIST}/xtemplate/drivers/zh-CN/2_3_1_1_1_17_1.xlsx ${DIST}/xtemplate/drivers
	mv -f ${DIST}/xtemplate/sync_time-armv5.sh ${DIST}/xtemplate/sync_time.sh
	rm -rf ${DIST}/xtemplate/drivers/en
	rm -rf ${DIST}/xtemplate/drivers/zh-CN

syswatch-armv5:
	mkdir -p ../syswatch/build
	cd ../syswatch/build; /bin/cmake .. --no-warn-unused-cli -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=TRUE -DCMAKE_BUILD_TYPE:STRING=Release -DCMAKE_C_COMPILER:FILEPATH=${C_COMPLIER_PATH} -DCMAKE_CXX_COMPILER:FILEPATH=${CXX_COMPLIER_PATH} -H${SYSWATCH_SOURCE_PATH} -B${SYSWATCH_SOURCE_PATH}/build -G "Unix Makefiles";make -j16
	mkdir -p ${DIST}/syswatch
	cp -rf ../syswatch/Resource/ini/config.ini ${DIST}/syswatch
	cp -rf ../syswatch/build/syswatch ${DIST}/syswatch
	cp -rf ../syswatch/shell/install.sh ${DIST}
	cp -rf ../syswatch/shell/init.sh ${DIST}
	cp -rf ../syswatch/shell/export_gpio.sh ${DIST}
	cp -rf ../syswatch/shell/upgrade.sh ${DIST}
	${COMPLIER_PATH}/bin/arm-xbrother-linux-gnueabi-strip ${DIST}/syswatch/syswatch

xweb-armv5:
	cd ../../xweb;git submodule foreach "git checkout .";git submodule update --init --recursive;git submodule foreach "git checkout master && git pull";make armv5
	mkdir -p ${DIST}/xweb
	cp -rf ../../xweb/config ${DIST}/xweb
	mv ${DIST}/xweb/config/global/config.armv5.json ${DIST}/xweb/config/global/config.json
	mv ${DIST}/xweb/config/global/timezone.armv5.json ${DIST}/xweb/config/global/timezone.json
	cp -rf ../../xweb/web_frontend ${DIST}/xweb
	cp -rf ../../xweb/xweb ${DIST}/xweb
	${COMPLIER_PATH}/bin/arm-xbrother-linux-gnueabi-strip ${DIST}/xweb/xweb



	



prepare:
	mkdir -p ${DIST}
	

clean:
	rm -rf ${DIST}
	cd ../syswatch/build; make clean
	cd ../../xweb; make clean
	cd ../build; make clean



