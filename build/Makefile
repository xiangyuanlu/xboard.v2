# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../)

# 安装包目录结构
DIRS = bin config platform third_party app driver processor metric protocol log

all:
	# 构建目录
	mkdir -p $(DIRS)
	# 二进制
	mv -f $(MAINPATH)/cmd/xboard/xboard.v2 bin
	# 启停脚本
	cp -f $(MAINPATH)/init/xboardConsole bin
	sed -i 's#^MAINPATH=.*#MAINPATH=$(CURPATH)#' bin/xboardConsole 
	# 平台库
	cp -f $(MAINPATH)/internal/app/collect/cli/libgrpc_cli.so platform
	cp -f $(MAINPATH)/internal/appmgr/libappmgr.so platform
	cp -f $(MAINPATH)/internal/pkg/proto/libproto_internal_pkg.so platform
	cp -f $(MAINPATH)/internal/pkg/util/libutil_internal_pkg.so platform
	cp -f $(MAINPATH)/pkg/cmdbapi/libcmdbapi_pkg.so platform
	cp -f $(MAINPATH)/pkg/error/liberror_pkg.so platform
	cp -f $(MAINPATH)/pkg/iotransfer/base/libbase_iotransfer_pkg.so platform
	cp -f $(MAINPATH)/pkg/iotransfer/serial/libserial_iotransfer_pkg.so platform
	cp -f $(MAINPATH)/pkg/iotransfer/tcp/libtcp_iotransfer_pkg.so platform
	cp -f $(MAINPATH)/pkg/iotransfer/udp/libudp_iotransfer_pkg.so platform
	cp -f $(MAINPATH)/pkg/util/archive/tar/libtar_pkg.so platform
	cp -f $(MAINPATH)/pkg/util/log/liblog_pkg.so platform
	cp -f $(MAINPATH)/pkg/util/net/http/http_client/libhttp_client_pkg.so platform
	cp -f $(MAINPATH)/pkg/util/os/libos_pkg.so platform
	cp -f $(MAINPATH)/pkg/util/strings/libstrings_pkg.so platform
	# 三方库
	rm -rf third_party
	mv -f $(MAINPATH)/third_party/grpc/cmake/build/install/lib third_party
	cp -f $(MAINPATH)/third_party/handy/libhandy.so third_party
	cp -f $(MAINPATH)/third_party/libgo/build/liblibgo.so third_party
	# 应用库
	cp -f $(MAINPATH)/internal/app/api/libapi_app.so app
	cp -f $(MAINPATH)/internal/app/collect/libcollect_app.so app
	cp -f $(MAINPATH)/internal/app/grpc/libgrpc_app.so app
	cp -f $(MAINPATH)/internal/app/process/libprocess_app.so app
	# 驱动库
	# cp -f $(MAINPATH)/internal/app/collect/drivers/asset/libasset_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/digit/libdigit_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/lecs/liblecs_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/modbus/libmodbus_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/santak/libsantak_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/snmp/libsnmp_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/strategy/libstrategy_driver.so driver
	# cp -f $(MAINPATH)/internal/app/collect/drivers/virtual/libvirtual_driver.so driver
	# 处理库
	# cp -f $(MAINPATH)/internal/app/process/processors/thresholdalarm/libthresholdalarm_processor.so processor 
	# 点表
	# 协议
	# 配置文件
	# cp -f $(MAINPATH)/configs/agents.json config/agents.json
	# sed -i 's#"updated_at":.*#"updated_at": '`date +%s`',#g' config/agents.json
	# sed -i 's#"version":.*#"version": "0.0.1",#g' config/agents.json
	# cp -f $(MAINPATH)/configs/api.json config/api.json
	# cp -f $(MAINPATH)/configs/collect.json config/collect.json
	# sed -i 's#"agents":.*#"agents": "$(CURPATH)/config/agents.json",#' config/collect.json
	# sed -i 's#"template_path":.*#"template_path": "$(CURPATH)/drivers",#' config/collect.json
	# sed -i 's#"protocol_path":.*#"protocol_path": "$(CURPATH)/protocol",#' config/collect.json
	# sed -i 's#"plugin_path":.*#"plugin_path": "$(CURPATH)/plugins",#' config/collect.json
	# cp -f $(MAINPATH)/configs/grpc.json config/grpc.json
	# cp -f $(MAINPATH)/configs/north.json config/north.json
	# cp -f $(MAINPATH)/configs/process.json config/process.json
	# sed -i 's#"processors": ".*#"processors": "$(CURPATH)/config/processors.json",#' config/process.json
	# sed -i 's#"plugin_path":.*#"plugin_path": "$(CURPATH)/plugins"#' config/process.json
	# cp -f $(MAINPATH)/configs/processors.json config/processors.json
	# sed -i 's#"updated_at":.*#"updated_at": '`date +%s`'#g' config/processors.json
	# sed -i 's#"version":.*#"version": "0.0.1",#g' config/processors.json
	# cp -f $(MAINPATH)/configs/resources.json config/resources.json
	# cp -f $(MAINPATH)/configs/strategy.json config/strategy.json
	# cp -f $(MAINPATH)/configs/tsdb.json config/tsdb.json
	# cp -f $(MAINPATH)/configs/watchdog.json config/watchdog.json
	# cp -f $(MAINPATH)/configs/xboard.json config/xboard.json
	# sed -i 's#"dir":.*#"dir": "$(CURPATH)/log",#' config/xboard.json
	# sed -i 's#"conf": ".*/\([^/]*\)#"conf": "$(CURPATH)/config/\1#' config/xboard.json
	# 执行权限
	chmod +x bin/*

clean:
	rm -rf $(DIRS)

