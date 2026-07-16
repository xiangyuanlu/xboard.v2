# 服务信息
include $(RUNTIME_ROOTFS)/etc/xbrother.env
SERVICE = xboard
SERVICE_PLATFORM = amd64 arm32 arm64
SERVICE_HARDWARE = general lightning_a rainbow_b rainbow_c rainbow_c02pro
SERVICE_PRODUCT_NAME = au gu ke
TIME=$(shell date +%s )
TAG_VERSION = 
ROOT_PATH=$(shell pwd )
XPK_BUILD_ARCHES ?= arm32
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


NULLSTRING :=
SPACE := $(NULLSTRING) #end

#-----------------------------------------------------------------
#驱动和北向源代码路径 后续代码重新组织完毕则可以删除掉
code_path=$(shell pwd)/..


#编译器路径
amd64_c_compiler_path="/usr/bin/x86_64-linux-gnu-gcc"
amd64_cxx_compiler_path="/usr/bin/x86_64-linux-gnu-g++"
arm32_c_compiler_path="/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-gcc"
arm32_cxx_compiler_path="/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/bin/arm-linux-g++"
arm64_c_compiler_path="/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-gcc"
arm64_cxx_compiler_path="/opt/aarch64--glibc--stable-2020.08-1/bin/aarch64-linux-g++"

# Cross-build zlib locations (avoid writing to /usr/local/lib via sudo)
arm64_zlib_libdir="/opt/aarch64--glibc--stable-2020.08-1/aarch64-buildroot-linux-gnu/sysroot/usr/lib"
arm64_zlib_incdir="/opt/aarch64--glibc--stable-2020.08-1/aarch64-buildroot-linux-gnu/sysroot/usr/include"
arm32_zlib_libdir="/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/arm-buildroot-linux-gnueabihf/sysroot/usr/lib"
arm32_zlib_incdir="/opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/arm-buildroot-linux-gnueabihf/sysroot/usr/include"
amd64_zlib_libdir="/usr/lib/x86_64-linux-gnu"
amd64_zlib_incdir="/usr/include"
#-----------------------------------------------------------------

define prepare_zlib_for_platform
	@destdir="$(ROOT_PATH)/.build-deps/$(1)"; \
	cc="$($(1)_c_compiler_path)"; \
	if [ ! -x "$$cc" ]; then \
		echo "compiler not found for platform $(1): $$cc"; exit 1; \
	fi; \
	rm -rf "$$destdir"; \
	mkdir -p "$$destdir/lib" "$$destdir/include"; \
	zlib_lib="$$($$cc -print-file-name=libz.so)"; \
	if [ ! -f "$$zlib_lib" ] || [ "$$zlib_lib" = "libz.so" ]; then \
		for candidate in \
			"$($(1)_zlib_libdir)/libz.so" \
			$($(1)_zlib_libdir)/libz.so.* \
			"$($(1)_zlib_libdir)/../lib/libz.so" \
			$($(1)_zlib_libdir)/../lib/libz.so.*; do \
			if [ -e "$$candidate" ]; then zlib_lib="$$candidate"; break; fi; \
		done; \
	fi; \
	if [ ! -f "$$zlib_lib" ] || [ "$$zlib_lib" = "libz.so" ]; then \
		echo "libz library not found for platform $(1)"; exit 1; \
	fi; \
	cp -P "$$zlib_lib" "$$destdir/lib/"; \
	libdir="$$(dirname "$$zlib_lib")"; \
	for extra in "$$libdir"/libz.so.*; do \
		if [ -e "$$extra" ] && [ "$$extra" != "$$zlib_lib" ]; then cp -P "$$extra" "$$destdir/lib/"; fi; \
	done; \
	if [ ! -e "$$destdir/lib/libz.so" ]; then \
		latest="$$(ls "$$destdir/lib"/libz.so.* 2>/dev/null | head -1)"; \
		if [ -n "$$latest" ]; then ln -sf "$$(basename "$$latest")" "$$destdir/lib/libz.so"; fi; \
	fi; \
	zlib_h="$$($$cc -print-file-name=include/zlib.h)"; \
	if [ ! -f "$$zlib_h" ] || [ "$$zlib_h" = "include/zlib.h" ]; then \
		if [ -f "$($(1)_zlib_incdir)/zlib.h" ]; then \
			zlib_h="$($(1)_zlib_incdir)/zlib.h"; \
		else \
			sysroot="$$($$cc -print-sysroot 2>/dev/null || true)"; \
			if [ -n "$$sysroot" ] && [ -f "$$sysroot/usr/include/zlib.h" ]; then \
				zlib_h="$$sysroot/usr/include/zlib.h"; \
			elif [ -n "$$sysroot" ] && [ -f "$$sysroot/include/zlib.h" ]; then \
				zlib_h="$$sysroot/include/zlib.h"; \
			elif [ -f "/usr/include/zlib.h" ]; then \
				zlib_h="/usr/include/zlib.h"; \
			else \
				echo "zlib.h not found for platform $(1)"; exit 1; \
			fi; \
		fi; \
	fi; \
	cp -f "$$zlib_h" "$$destdir/include/zlib.h"; \
	zconf_h="$$(dirname "$$zlib_h")/zconf.h"; \
	if [ -f "$$zconf_h" ]; then \
		cp -f "$$zconf_h" "$$destdir/include/zconf.h"; \
	else \
		echo "zconf.h not found beside $$zlib_h for platform $(1)"; exit 1; \
	fi
endef

define env_exchange
	@sed -i -e "s|@INSTALL_PATH@|$(INSTALL_PATH)|g" $(1)
	@sed -i -e "s|@PRODUCT_DIR@|$(INSTALL_PATH)/$(SERVICE)|g" $(1)
	@sed -i -e "s|@PLATFORM@|$(PLATFORM)|g" $(1)
	@sed -i -e "s|@HARDWARE@|$(HARDWARE)|g" $(1)
	@sed -i -e "s|@RUNTIME_ROOTFS@|$(RUNTIME_ROOTFS)|g" $(1)
endef

#编译arm32\arm64\amd64平台，把编译结果考到相应目录
define compile_by_platform
	##按平台编译
	$(call prepare_zlib_for_platform,$(1))
	/bin/cmake --no-warn-unused-cli -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=TRUE \
	-DCMAKE_BUILD_TYPE:STRING=$(PACKAGES_MODEL) \
	-DCMAKE_C_COMPILER:FILEPATH=$($(1)_c_compiler_path) \
	-DCMAKE_CXX_COMPILER:FILEPATH=$($(1)_cxx_compiler_path) \
	-Dprotobuf_WITH_ZLIB:BOOL=OFF \
	-DZLIB_LIBRARY:FILEPATH=$(ROOT_PATH)/.build-deps/$(1)/lib/libz.so \
	-DZLIB_INCLUDE_DIR:PATH=$(ROOT_PATH)/.build-deps/$(1)/include \
	-DCMAKE_PREFIX_PATH=$(ROOT_PATH)/.build-deps/$(1) \
	-DCMAKE_LIBRARY_PATH=$(ROOT_PATH)/.build-deps/$(1)/lib \
	-DCMAKE_INCLUDE_PATH=$(ROOT_PATH)/.build-deps/$(1)/include \
	-H$(code_path) -B$(code_path)/build -G "Unix Makefiles"
	cd $(code_path)/build;make clean;make -j8

	##拷贝二进制文件和动态库到各自的平台目录下
	cd ${ROOT_PATH}
	rm -rf bin/linux_$(1)
	rm -rf lib/linux_$(1)
	mkdir -p bin/linux_$(1)
	mkdir -p lib/linux_$(1)
	cp  -f $(code_path)/dist/bin/*  bin/linux_$(1)
	##裸金属自包含启动器（PT_INTERP 钉死容器路径的绕行，见 xboard-launch 头注释）
	cp -f xboard-launch bin/linux_$(1)/xboard-launch
	chmod +x bin/linux_$(1)/xboard-launch
	cp -rf $(code_path)/dist/libs lib/linux_$(1)
	cp -rf $(code_path)/dist/plugins lib/linux_$(1)
	if [ "$(1)" = "arm32" ]; then \
		echo "arm32 call";  \
		cp -rf libsystem_embedded lib/linux_$(1); \
		cp -f libsystem_embedded/libatomic.so.1 lib/linux_$(1)/libs; \
	elif [ "$(1)" = "amd64" ]; then \
		echo "amd64 call"; \
		cp -rf libsystem_centos lib/linux_$(1); \
	else \
		echo "arm64 call"; \
		cp -rf libsystem_arm64 lib/linux_$(1); \
		cp -f libsystem_arm64/libatomic.so.1 lib/linux_$(1)/libs; \
	fi

endef

#创建etc目录，生成相应的配置文件
define create_ect
	##创建etc目录并拷贝配置为文件到etc/config
	cd ${ROOT_PATH}
	#rm -rf ./etc
	#cp -rf ./etc_template ./etc
	cp $(code_path)/configs/*.json ./etc/config
	rm etc/config/apps.json etc/config/env.json etc/config/north.json
	cp apps.json env_new.json north.json etc/config
	mv etc/config/env_new.json  etc/config/env.json
	sed -i "s/@TIMESTAMP@/${TIME}/g" etc/config/*

	##KE所需要的特殊配置
	cp -f ./ctl_xboard.yaml etc/control
	cp -f ./xboard.toml etc/confd/conf.d
	##旧的刷配置方式
	mkdir -p etc/confd/templates/xboard
	cp -f ./collect_ke.json.tmpl etc/confd/templates/xboard
	##新的刷配置方式：chart 配置轨模板固化在 etc/chart/templates/config/config.yaml
	##（ConfigMap 渲染 env.json + collect_ke.json，见该文件头注释），不再从
	##collect_ke_new.json.tmpl 派生（该 tmpl 长期 0 字节，getv sed 是对空文件跑的死逻辑）
	cp -f ./xboard.xbrother ./xboard.xbrother.arm64 ./xboard.xbrother.embedded ./etc/monitrc

	##删除不需要的插件
	rm -rf $(ROOT_PATH)/lib/linux_arm32/libmqtt_northor.so
	rm -rf $(ROOT_PATH)/lib/linux_arm64/libmqtt_northor.so
	rm -rf $(ROOT_PATH)/lib/linux_amd64/libmqtt_northor.so
endef

define pack_from_xpk
	##删除旧的文件和打包工具，下载最新的工具
	echo "version=$(1)"
	rm -rf ./output
	rm -f ./xpk
	wget pub.yanfa.xbrother.com:8000/Tools/xpk
	chmod +x ./xpk
	./xpk pack -m manifest.yaml -t=$(1)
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
	if ls /usr/local/lib/libz.* 1> /dev/null 2>&1; then \
		sudo rm -rf /usr/local/lib/libz.*; \
	fi
	sudo cp -P /opt/aarch64--glibc--stable-2020.08-1/aarch64-buildroot-linux-gnu/sysroot/usr/lib/libz.* /usr/local/lib
	cd $(code_path)
	$(call compile_by_platform,arm64)
	cd $(code_path)/build;make clean;

	##编译arm32
	if ls /usr/local/lib/libz.* 1> /dev/null 2>&1; then \
		sudo rm -rf /usr/local/lib/libz.*; \
	fi
	sudo cp -P /opt/arm-buildroot-linux-gnueabihf_sdk-buildroot/arm-buildroot-linux-gnueabihf/sysroot/usr/lib/libz.* /usr/local/lib
	cd $(code_path)
	$(call compile_by_platform,arm32)
	cd $(code_path)/build;make clean;

	##编译x86
	if ls /usr/local/lib/libz.* 1> /dev/null 2>&1; then \
		sudo rm -rf /usr/local/lib/libz.*; \
	fi
	sudo cp -P /usr/lib/x86_64-linux-gnu/libz.* /usr/local/lib
	cd $(code_path)
	$(call compile_by_platform,amd64)

	##创建ect配置路径
	$(call create_ect)

	##打包
	$(call pack_from_xpk,$(TAG_VERSION))

	##添加旧采集的tag，避免其他人打包出错
	echo 1.4.78 > VERSION.txt
	echo 1.4.80 >> VERSION.txt
	##生成VERSION文件
	git for-each-ref --sort=creatordate --format='%(refname)' | grep refs/tags | sed -e 's:refs/tags/::g' >> VERSION.txt

build_arches:
	##按 XPK_BUILD_ARCHES 构建指定架构，示例 make build_arches XPK_BUILD_ARCHES="arm32 amd64"
	$(if $(SERVICE),    @echo "'SERVICE' parameter is legal，value is '$(SERVICE)'",        @echo "'SERVICE' parameter is illegal" && exit 1)
	$(if $(TAG_VERSION),@echo "'TAG_VERSION' parameter is legal，value is '$(TAG_VERSION)'",@echo "'TAG_VERSION' parameter is illegal" && exit 1)
	$(if $(filter $(PACKAGE_MODEL_LIST),$(subst $(SPACE),,$(PACKAGE_MODEL))),@echo "'PACKAGE_MODEL' parameter is legal，value is '$(PACKAGE_MODEL)'",@echo "'PACKAGE_MODEL' parameter is illegal" && exit 1)
	@echo "XPK_BUILD_ARCHES=$(XPK_BUILD_ARCHES)"
	echo "Service:$(SERVICE)" > VERSION
	echo "Tag:$(TAG_VERSION)" >> VERSION
	@set -e; \
	for arch in $(XPK_BUILD_ARCHES); do \
		echo "Building XPK target arch=$$arch"; \
		case "$$arch" in \
			arm32) $(MAKE) arm32 -e PACKAGES_MODEL="$(PACKAGES_MODEL)" TAG_VERSION="$(TAG_VERSION)" ;; \
			arm64) $(MAKE) arm64 -e PACKAGES_MODEL="$(PACKAGES_MODEL)" TAG_VERSION="$(TAG_VERSION)" ;; \
			amd64|x86) $(MAKE) x86 -e PACKAGES_MODEL="$(PACKAGES_MODEL)" TAG_VERSION="$(TAG_VERSION)" ;; \
			*) echo "Unsupported XPK_BUILD_ARCHES entry: $$arch"; exit 1 ;; \
		esac; \
	done
	@set -e; \
	for arch in $(XPK_BUILD_ARCHES); do \
		case "$$arch" in \
			arm32) platform=arm32 ;; \
			arm64) platform=arm64 ;; \
			amd64|x86) platform=amd64 ;; \
			*) echo "Unsupported XPK_BUILD_ARCHES entry: $$arch"; exit 1 ;; \
		esac; \
		if [ ! -f "bin/linux_$$platform/xboard.v2" ]; then \
			echo "Missing XPK binary for arch=$$arch: bin/linux_$$platform/xboard.v2"; \
			ls -lah "bin/linux_$$platform" 2>/dev/null || true; \
			exit 1; \
		fi; \
	done
	$(call create_ect)
	$(call pack_from_xpk,$(TAG_VERSION))

prepare_pack:
	$(if $(TAG_VERSION),@echo "'TAG_VERSION' parameter is legal，value is '$(TAG_VERSION)'",@echo "'TAG_VERSION' parameter is illegal" && exit 1)
	echo "Service:$(SERVICE)" > VERSION
	echo "Tag:$(TAG_VERSION)" >> VERSION
	$(call create_ect)

pack:
	##测试构建环境参数,示例 make pack -e  TAG_VERSION=1.0.0
	@echo "TAG_VERSION=$(TAG_VERSION)"
	$(call pack_from_xpk,$(TAG_VERSION))
	#目前需要手动拷贝到xboard发布目录
	# http://pub.yanfa.xbrother.com/publish_new/Modules/xboard/
	# - ls ./output/*.tgz ./output/*.md5 | xargs -i gopub -dir /publish_new/Modules/xboard/ -file {}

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
	cp -rf ./etc/config ./config
	cp -rf ./Console ./bin/xboardConsole
	sed -i 's#INSTALL_PATH#$(shell realpath $(shell pwd))#g' config/env.json
	sed -i 's#RUNTIME_ROOTFS#$(RUNTIME_ROOTFS)#g' config/env.json
	sed -i 's#@RUNTIME_ROOTFS@#$(RUNTIME_ROOTFS)#g' config/collect_ke.json
	sed -i 's#^MAINPATH=.*#MAINPATH=$(shell realpath $(shell pwd))#' bin/xboardConsole
	sed -i 's#@RUNTIME_ROOTFS@#$(RUNTIME_ROOTFS)#g' bin/xboardConsole
	sed -i 's#@LOGPATH@#$(RUNTIME_ROOTFS)/opt/log#g' config/xboard.json

	##代理
	# cp -rf ./config/xboard.toml $(RUNTIME_ROOTFS)/etc/confd/conf.d/xboard.toml
	$(call env_exchange,$(RUNTIME_ROOTFS)/etc/confd/conf.d/xboard.toml)

	##同步驱动插件
	-mkdir -p $(RUNTIME_ROOTFS)/opt/xbrother/xboard/plugins
	cp -rf ./lib/plugins/* $(RUNTIME_ROOTFS)/opt/xbrother/xboard/plugins
	cp -rf ./config/agents.json $(RUNTIME_ROOTFS)/opt/xbrother/xboard/plugins
	sed -i "s/@TIMESTAMP@/${TIME}/g" $(RUNTIME_ROOTFS)/opt/xbrother/xboard/plugins/agents.json

	##安装服务monit配置
	if ([[ "$(PLATFORM)" == "arm32" ]]) || ([[ "$(PLATFORM)" == "embedded" ]]); then \
		cp -rf ./libsystem_embedded/* $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_arm32/libsystem_embedded; \
		patchelf --set-interpreter $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_arm32/libsystem_embedded/ld-linux-armhf.so.3  ./bin/xboard.v2; \
		patchelf --set-rpath $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_arm32/libsystem_embedded ./bin/xboard.v2; \
		cp -rf $(SERVICE).xbrother.arm32 $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother; \
	elif ([[ "$(PLATFORM)" == "arm64" ]]); then \
		cp -rf ./libsystem_arm64/* $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_arm64/libsystem_arm64; \
		patchelf --set-interpreter $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_arm64/libsystem_arm64/ld-linux-aarch64.so.1  ./bin/xboard.v2; \
		patchelf --set-rpath $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_arm64/libsystem_arm64 ./bin/xboard.v2; \
		cp -rf $(SERVICE).xbrother.arm64 $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother; \
	else \
		cp -rf ./libsystem_centos/* $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_amd64/libsystem_centos; \
		patchelf --set-interpreter $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_amd64/libsystem_centos/ld-linux-x86-64.so.2 ./bin/xboard.v2; \
		patchelf --set-rpath $(RUNTIME_ROOTFS)/opt/xbrother/xboard/lib/linux_amd64/libsystem_centos ./bin/xboard.v2; \
		cp -rf $(SERVICE).xbrother $(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother; \
	fi;

	cp -rf  ./config/ctl_$(SERVICE).yaml $(RUNTIME_ROOTFS)/etc/xnomd/pod/ctl_$(SERVICE).yaml
	$(call env_exchange,$(RUNTIME_ROOTFS)/etc/monit.d/$(SERVICE).xbrother)
	
	##模板文件
	mkdir -p $(RUNTIME_ROOTFS)/etc/confd/conf.d
	mkdir -p $(RUNTIME_ROOTFS)/etc/confd/templates/xboard
	## sed -i 's#@RUNTIME_ROOTFS@#$(RUNTIME_ROOTFS)#g'  ./config/collect_ke.json
	cp -rf ./config/collect_ke.json.tmpl $(RUNTIME_ROOTFS)/etc/confd/templates/xboard/collect_ke.json.tmpl
	$(call env_exchange,$(RUNTIME_ROOTFS)/etc/confd/templates/xboard/collect_ke.json.tmpl)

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
	rm -rf $(RUNTIME_ROOTFS)/opt/xbrother/xboard
	rm -f $(RUNTIME_ROOTFS)/etc/confd/templates/xboard/collect_ke.json.tmpl

tests:
	##测试服务相关状态
	if [ `monit summary | grep $(SERVICE) | grep 'OK' | wc -l` -eq 0 ]; then echo "Service Monitor Status Error"; exit 1; fi

backup_list:
	@echo "{}"

backup:
	##模块数据备份

restore:
	##模块数据还原

arm32:
	$(call compile_by_platform,arm32)
	cd $(code_path)/build;make clean;

arm64:
	$(call compile_by_platform,arm64)
	cd $(code_path)/build;make clean;

x86:
	cd $(code_path)
	$(call compile_by_platform,amd64)
	$(call create_ect)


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
	-rm ${ROOT_PATH}/output/* -rf
