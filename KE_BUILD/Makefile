# 服务信息
include $(RUNTIME_ROOTFS)/etc/xbrother.env
SERVICE = xboard
SERVICE_PLATFORM = amd64 arm32 arm64
SERVICE_HARDWARE = general lightning_a rainbow_b rainbow_c
SERVICE_PRODUCT_NAME = au gu ke
TIME=$(shell date +%s )
TAG_VERSION = $(shell git for-each-ref --sort=creatordate --format='%(refname)' | grep refs/tags | sed -e 's:refs/tags/::g' | tail -1)
ROOT_PATH=$(shell pwd )
# 打包参数
PACKAGE_NAME := $(SERVICE)-$(TAG_VERSION)-$(PACKAGES_MODEL)
PACKAGE_FILES = bin \
				lib \
				etc \
				VERSION \
				module.yaml \
				Makefile \
				manifest.yaml \
				xboardConsole \


PACKAGE_MODEL = $(PACKAGES_MODEL)
PACKAGE_MODEL_LIST = release debug
PACKAGE_BUILD = `date +%FT%T%z`
PACKAGE_COMMIT_SHA1 = `git rev-parse HEAD`

# 升级脚本列表
UPGRADE_SCRIPT_LIST = $(wildcard ./etc/upgrade/*)

# 相关变量
PLATFORM := $(PLATFORM)
HARDWARE := $(HARDWARE)
LANGUAGE := $(LANGUAGE)
INSTALL_PATH := $(INSTALL_PATH)
PRODUCT_NAME := $(PRODUCT_NAME)

# ifeq ($(PRODUCT_NAME),au)
# PRODUCT_PATH=/opt/au
# else
# PRODUCT_PATH=/opt/gu
# endif

NULLSTRING :=
SPACE := $(NULLSTRING) #end

#-----------------------------------------------------------------
#驱动和北向源代码路径 后续代码重新组织完毕则可以删除掉
code_path=$(shell pwd)/..


#编译器路径
x86_c_compiler_path="/usr/bin/x86_64-linux-gnu-gcc"
x86_cxx_compiler_path="/usr/bin/x86_64-linux-gnu-g++"
armv7_c_compiler_path="/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc"
armv7_cxx_compiler_path="/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-g++"
arm64_c_compiler_path="/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc"
arm64_cxx_compiler_path="/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-g++"
#-----------------------------------------------------------------

define env_exchange
	@sed -i -e "s|@INSTALL_PATH@|$(INSTALL_PATH)|g" $(1)
	@sed -i -e "s|@PRODUCT_DIR@|$(INSTALL_PATH)/$(SERVICE)|g" $(1)
	@sed -i -e "s|@PLATFORM@|$(PLATFORM)|g" $(1)
	@sed -i -e "s|@HARDWARE@|$(HARDWARE)|g" $(1)
	@sed -i -e "s|@RUNTIME_ROOTFS@|$(RUNTIME_ROOTFS)|g" $(1)
endef

.PHONY: noparam build_env env build install uninstall tests backup restore upgrade build_simple

noparam:
	@echo '请输入相关执行参数: install, uninstall'
	@exit 1

build:
	##测试构建环境参数,示例 make build -e PLATFORM=all PACKAGES_MODEL=release TAG_VERSION=1.0.0
	$(if $(SERVICE),    @echo "'SERVICE' parameter is legal，value is '$(SERVICE)'",        @echo "'SERVICE' parameter is illegal" && exit 1)
	$(if $(TAG_VERSION),@echo "'TAG_VERSION' parameter is legal，value is '$(TAG_VERSION)'",@echo "'TAG_VERSION' parameter is illegal" && exit 1)
	$(if $(filter $(PACKAGE_MODEL_LIST),$(subst $(SPACE),,$(PACKAGE_MODEL))),@echo "'PACKAGE_MODEL' parameter is legal，value is '$(PACKAGE_MODEL)'",@echo "'PACKAGE_MODEL' parameter is illegal" && exit 1)
	
	##生成VERSION文件
	echo "Service:$(SERVICE)" > VERSION
	echo "Tag:$(TAG_VERSION)" >> VERSION

	##编译arm64
	/bin/cmake --no-warn-unused-cli -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=TRUE \
	-DCMAKE_BUILD_TYPE:STRING=$(PACKAGES_MODEL) \
	-DCMAKE_C_COMPILER:FILEPATH=$(arm64_c_compiler_path) \
	-DCMAKE_CXX_COMPILER:FILEPATH=$(arm64_cxx_compiler_path) \
	-H$(code_path) -B$(code_path)/build -G "Unix Makefiles"
	cd $(code_path)/build;make clean;make -j16

	##拷贝二进制文件和动态库到arm目录下
	cd ${ROOT_PATH}
	rm -rf bin/linux_arm64
	rm -rf lib/linux_arm64
	mkdir -p bin/linux_arm64
	mkdir -p lib/linux_arm64
	cp  -f $(code_path)/dist/bin/*  bin/linux_arm64
	cp -rf $(code_path)/dist/libs lib/linux_arm64
	cp -rf $(code_path)/dist/plugins lib/linux_arm64
	cp -rf libsystem_arm64 lib/linux_arm64
	cp -f $(code_path)/init/xboardConsole bin/linux_arm64
	chmod 777 bin/linux_arm64/xboardConsole
	## 清理arm64编译结果
	cd $(code_path)/build;make clean;

	##先编译arm32
	/bin/cmake --no-warn-unused-cli -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=TRUE \
	-DCMAKE_BUILD_TYPE:STRING=$(PACKAGES_MODEL) \
	-DCMAKE_C_COMPILER:FILEPATH=$(armv7_c_compiler_path) \
	-DCMAKE_CXX_COMPILER:FILEPATH=$(armv7_cxx_compiler_path) \
	-H$(code_path) -B$(code_path)/build -G "Unix Makefiles"
	cd $(code_path)/build;make clean;make -j16

	##移动驱动和北向文件和平台文件
	cd ${ROOT_PATH}
	rm -rf bin/linux_arm32
	rm -rf lib/linux_arm32
	mkdir -p bin/linux_arm32
	mkdir -p lib/linux_arm32
	cp  $(code_path)/dist/bin/*  bin/linux_arm32
	cp -rf $(code_path)/dist/libs lib/linux_arm32
	cp -rf $(code_path)/dist/plugins lib/linux_arm32
	cp -rf libsystem_embedded lib/linux_arm32
	mv lib/linux_arm32/libsystem_embedded lib/linux_arm32/libsystem_arm32
	cp -f $(code_path)/init/xboardConsole bin/linux_arm32
	chmod 777 bin/linux_arm32/xboardConsole
	##清理armv7编译结果
	cd $(code_path)/build;make clean;

	##再编译x86
	/bin/cmake .. --no-warn-unused-cli -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=TRUE  \
	-DCMAKE_BUILD_TYPE:STRING=$(PACKAGES_MODEL) \
	-DCMAKE_C_COMPILER:FILEPATH=$(x86_c_compiler_path) \
	-DCMAKE_CXX_COMPILER:FILEPATH=$(x86_cxx_compiler_path) \
	-H$(code_path) -B$(code_path)/build -G "Unix Makefiles"
	cd $(code_path)/build;make -j16

	##移动驱动和北向文件和平台文件
	cd ${ROOT_PATH}
	rm -rf bin/linux_amd64
	rm -rf lib/linux_amd64
	mkdir -p bin/linux_amd64
	mkdir -p lib/linux_amd64
	cp  -f $(code_path)/dist/bin/*  bin/linux_amd64
	cp -rf $(code_path)/dist/libs lib/linux_amd64
	cp -rf $(code_path)/dist/plugins lib/linux_amd64
	cp -rf libsystem_centos lib/linux_amd64
	mv lib/linux_amd64/libsystem_centos lib/linux_amd64/libsystem_amd64
	cp -f $(code_path)/init/xboardConsole bin/linux_amd64
	chmod 777 bin/linux_amd64/xboardConsole

	##创建etc目录并拷贝配置为文件到etc/config
	rm -rf ./etc
	cp -rf ./etc_template ./etc
	cp $(code_path)/configs/*.json ./etc/config
	rm etc/config/apps.json etc/config/env.json etc/config/north.json
	cp apps.json env.json north.json etc/config
	sed -i "s/@TIMESTAMP@/${TIME}/g" etc/config/*
	
	##KE所需要的特殊配置
	cp -f ./ctl_xboard.yaml etc/control
	cp -f ./xboard.toml etc/confd/conf.d
	cp -f ./collect_ke.json.tmpl etc/confd/templates
	mv etc/confd/templates/collect_ke.json.tmpl etc/confd/templates/collect_ke.json
	cp -f ./collect_ke.json.tmpl etc/chart/templates/migrations/config
	mv etc/chart/templates/migrations/config/collect_ke.json.tmpl etc/chart/templates/migrations/config/collect_ke.json
	sed -i "s/getv/.Values.global.runtime/g" etc/chart/templates/migrations/config/collect_ke.json
	cp -f ./xboard.xbrother ./xboard.xbrother.arm64 ./xboard.xbrother.arm32 ./etc/monitrc

	##删除不需要的插件
	rm -rf $(ROOT_PATH)/lib/linux_arm32/libmqtt_northor.so
	rm -rf $(ROOT_PATH)/lib/linux_arm64/libmqtt_northor.so
	rm -rf $(ROOT_PATH)/lib/linux_amd64/libmqtt_northor.so


	##新的打包方式，使用xpk工具
	# wget pub.yanfa.xbrother.com:8000/Tools/xpk
	chmod +x ./xpk
	./xpk pack -m manifest.yaml -t=$(TAG_VERSION)


	##添加旧采集的tag，避免其他人打包出错
	echo 1.4.78 > VERSION.txt
	echo 1.4.80 >> VERSION.txt
	##生成VERSION文件
	git for-each-ref --sort=creatordate --format='%(refname)' | grep refs/tags | sed -e 's:refs/tags/::g' >> VERSION.txt
	
pack:
	##打包模块
	rm -f $(PACKAGE_NAME).tgz $(PACKAGE_NAME).md5
	$(if $(filter release,$(PACKAGE_MODEL)), tar -zcf $(PACKAGE_NAME).tgz $(PACKAGE_FILES),)
	@echo "Output package $(PACKAGE_NAME).tgz Success"
	@echo "Time:`date +%s`" > $(PACKAGE_NAME).md5
	@echo "MD5:`md5sum $(PACKAGE_NAME).tgz | awk -F ' ' '{print $$1}'`" >> $(PACKAGE_NAME).md5
	@echo "Output MD5 $(PACKAGE_NAME).md5 Success"

deploy_env backup upgrade: TAG_VERSION := $(shell if [ -f 'VERSION' ]; then cat VERSION | grep 'Tag' | awk -F ':' '{print $$2}'; fi)
upgrade: DB_VERSION := $(shell if [ -f '$(BACKUP_PATH)/DBVERSION' ]; then cat $(BACKUP_PATH)/DBVERSION | grep 'DBVersion' | awk -F ':' '{print $$2}'; fi)
restore upgrade: BACKUP_MODE := $(shell if [ -f '$(BACKUP_PATH)/DBVERSION' ]; then cat $(BACKUP_PATH)/DBVERSION | grep 'BackupMode' | awk -F ':' '{print $$2}'; fi)

deploy_env:
	##测试部署环境参数
	$(if $(SERVICE),     @echo "'SERVICE' parameter is legal，value is '$(SERVICE)'",          @echo "'SERVICE' parameter is illegal" && exit 1)
	$(if $(TAG_VERSION), @echo "'TAG_VERSION' parameter is legal，value is '$(TAG_VERSION)'",  @echo "'TAG_VERSION' parameter is illegal" && exit 1)
	$(if $(INSTALL_PATH),@echo "'INSTALL_PATH' parameter is legal，value is '$(INSTALL_PATH)'",@echo "'INSTALL_PATH' parameter is illegal" && exit 1)
	$(if $(filter $(SERVICE_PRODUCT_NAME),$(subst $(SPACE),,$(PRODUCT_NAME))),@echo "'PRODUCT_NAME' parameter is legal，value is $(PRODUCT_NAME)",@echo "'PRODUCT_NAME' parameter is illegal" && exit 1)
	$(if $(filter $(SERVICE_PLATFORM),$(subst $(SPACE),,$(PLATFORM))),@echo "'PLATFORM' parameter is legal，value is $(PLATFORM)",@echo "'PLATFORM' parameter is illegal" && exit 1)
	$(if $(filter $(SERVICE_HARDWARE),$(subst $(SPACE),,$(HARDWARE))),@echo "'HARDWARE' parameter is legal，value is $(HARDWARE)",@echo "'HARDWARE' parameter is illegal" && exit 1)

dbinit:
	##数据库初始化

install: deploy_env
	##安装服务相关配置 示例 make install INSTALL_PATH=/opt/xbrother PRODUCT_NAME=gu HARDWARE=general PLATFORM=arm32 | make install INSTALL_PATH=/opt/xbrother PRODUCT_NAME=ke HARDWARE=general PLATFORM=amd64 | make install INSTALL_PATH=/opt/xbrother PRODUCT_NAME=gu HARDWARE=general PLATFORM=arm64
	rm -rf $(INSTALL_PATH)/$(SERVICE)
	ln -sf $(shell realpath $(shell pwd)) $(INSTALL_PATH)/$(SERVICE)
	mkdir -p ./bin
	cp -rf ./bin/linux_$(PLATFORM) ./bin
	cp -rf ./lib/linux_$(PLATFORM) ./
	cp -rf ./etc/config ./
	cp -rf ./xboardConsole ./bin/xboardConsole
	sed -i 's#INSTALL_PATH#$(shell realpath $(shell pwd))#g' config/env.json
	sed -i 's#RUNTIME_ROOTFS#$(RUNTIME_ROOTFS)#g' config/env.json
	sed -i 's#@RUNTIME_ROOTFS@#$(RUNTIME_ROOTFS)#g' config/collect_ke.json
	sed -i 's#^MAINPATH=.*#MAINPATH=$(shell realpath $(shell pwd))#' bin/xboardConsole
	sed -i 's#@RUNTIME_ROOTFS@#$(RUNTIME_ROOTFS)#g' bin/xboardConsole
	sed -i 's#@LOGPATH@#$(RUNTIME_ROOTFS)/opt/log#g' config/xboard.json

	##代理
	cp -rf ./config/xboard.toml $(RUNTIME_ROOTFS)/etc/confd/conf.d/xboard.toml
	$(call env_exchange,$(RUNTIME_ROOTFS)/etc/confd/conf.d/xboard.toml)

	##同步驱动插件
	-mkdir -p $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/plugins
	cp -rf ./plugins/* $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/plugins
	cp -rf ./config/agents.json $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/plugins
	sed -i "s/@TIMESTAMP@/${TIME}/g" $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/plugins/agents.json

	##程序依赖的系统库目录
	-mkdir -p $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/libsystem_$(PLATFORM)
	cp -rf ./libsystem_$(PLATFORM)/* $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/libsystem_$(PLATFORM)

	## rootless and user install rootfs ,using patchelf cmd, and would modify bin file
	if [ $(RUNTIME_ROOTLESS) ]; then \
		if [[ "$(RUNTIME_ROOTLESS)" = "true" ]]; then \
			patchelf --set-interpreter $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/libsystem_$(PLATFORM)/ld-linux-x86-64.so.2  ./bin/xboard.v2; \
			patchelf --set-rpath $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard/libsystem_$(PLATFORM) ./bin/xboard.v2; \
		fi; \
	fi;

	##安装服务monit配置
	if ([[ "$(PLATFORM)" = "arm32" ]]); then \
		cp -rf $(SERVICE).xbrother.arm32 $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother; \
	elseif ([[ "$(PLATFORM)" = "arm64" ]]); then \
		cp -rf $(SERVICE).xbrother.arm64 $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother; \
	else \
		cp -rf $(SERVICE).xbrother $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother; \
	fi;

	cp -rf  ./config/ctl_$(SERVICE).yaml $(RUNTIME_ROOTFS)/etc/xnomd/pod/ctl_$(SERVICE).yaml
	$(call env_exchange,$(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother)
	
	##模板文件
	mkdir -p $(RUNTIME_ROOTFS)/etc/confd/conf.d
	mkdir -p $(RUNTIME_ROOTFS)/etc/confd/templates
	## sed -i 's#@RUNTIME_ROOTFS@#$(RUNTIME_ROOTFS)#g'  ./config/collect_ke.json.tmpl
	cp -rf ./config/collect_ke.json.tmpl $(RUNTIME_ROOTFS)/etc/confd/templates/collect_ke.json.tmpl
	$(call env_exchange,$(RUNTIME_ROOTFS)/etc/confd/templates/collect_ke.json.tmpl)

	##Server Node
	if [ $(PROFILE_PATH) ] && [ "$(PROFILE_PATH)" != "" ]; then \
	    echo "source $(PROFILE_PATH)"; \
		$(eval LOCAL_HOST := $(shell source $(PROFILE_PATH);echo $$LOCAL_HOST ) ) \
	fi
	if [ $(SERVICE_HOSTS) ] && [ $(LOCAL_HOST) ]; then \
		$(eval node_index := $(shell echo $(SERVICE_HOSTS) | grep -bo $(LOCAL_HOST) | cut -d: -f1 )) \
		if [ $(node_index)  ] && [ $(node_index) -gt 1  ];then \
			$(eval substring := $(shell echo $(SERVICE_HOSTS) | cut -c1-$(node_index))) \
            $(eval server_node := $(shell echo $(substring) | grep -o ',' |  wc -l)) \
			sed -i 's#INSTALL_SERVER_NODE#$(server_node)#g' config/env.json; \
		fi;\
	fi
	sed -i 's#INSTALL_SERVER_NODE#0#g' config/env.json;
	
	##启动相关服务进程
	@-monit > /dev/null 2>&1
	@while [ `monit summary | grep -w $(SERVICE) | wc -l` -eq 0 ]; do monit > /dev/null 2>&1; monit reload > /dev/null 2>&1; sleep 0.2; done
	if [ -e $(RUNTIME_ROOTFS)/etc/xnomd/shell/xboard.sh ]; then rm -rf $(RUNTIME_ROOTFS)/etc/xnomd/shell/xboard.sh;monit restart xnomd-agent > /dev/null 2>&1; fi
	-monit kill $(SERVICE)

uninstall: deploy_env
	##停止相关服务进程
	@-monit > /dev/null 2>&1
	-monit stop $(SERVICE)
	##卸载服务monit配置
	rm -f $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother
	@-monit reload > /dev/null 2>&1
	##卸载模板文件
	rm -f $(RUNTIME_ROOTFS)/etc/confd/conf.d/$(SERVICE).toml
	##卸载服务相关配置
	-rm -rf $(INSTALL_PATH)/$(SERVICE)
	rm -rf $(RUNTIME_ROOTFS)/opt/data/glusterfsdata/mount/xboard
	rm -f $(RUNTIME_ROOTFS)/etc/confd/templates/collect_ke.json.tmpl

tests:
	##测试服务相关状态
	if [ `monit summary | grep $(SERVICE) | grep 'OK' | wc -l` -eq 0 ]; then echo "Service Monitor Status Error"; exit 1; fi

backup_list:
	@echo "{}"

backup:
	##模块数据备份

restore:
	##模块数据还原

upgrade:
	##获取etc/upgrade升级版本列表
	##运行DB_VERSION到TAG_VERSION之间及TAG_VERSION的升级Makefile
	@for item in `ls etc/upgrade/ | grep -E '^[[:digit:]]*(\.[[:digit:]]*){2,3}' | sort -V`; do \
	if [ `echo "$$item $(DB_VERSION)" | tr " " "\n" | sort -rV | head -n 1` == "$$item" \
	-a `echo "$$item $(TAG_VERSION)" | tr " " "\n" | sort -rV | head -n 1` == "$(TAG_VERSION)" \
	-a "$$item" != "$(DB_VERSION)" ]; then \
	echo $$item; \
	$(MAKE) --file etc/upgrade/$$item/Makefile -e BACKUP_MODE=$(BACKUP_MODE); \
	fi; \
	done
	

clean:
	-rm -rf ../build
	-rm -rf ../north/build
	-rm -rf ../drivers/build
	-rm -f *.tgz *.md5
	-rm ${ROOT_PATH}/lib/* -rf
	-rm ${ROOT_PATH}/bin/* -rf
	-rm ${ROOT_PATH}/etc/* -rf
	-rm ${ROOT_PATH}/output/* -rf

	