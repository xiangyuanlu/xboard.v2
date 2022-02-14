# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../)

# 安装包目录结构
DIRS = bin config platform third_party app driver processor metric protocol log

all: $(DIRS)

# 二进制和启停脚本
BINS = $(MAINPATH)/cmd/xboard/xboard.v2 \
	   $(MAINPATH)/init/xboardConsole

bin: $(BINS)
	mkdir -p bin
	mv -f $(MAINPATH)/cmd/xboard/xboard.v2 bin
	cp -f $(MAINPATH)/init/xboardConsole bin
	sed -i 's#^MAINPATH=.*#MAINPATH=$(CURPATH)#' bin/xboardConsole 
	chmod +x bin/*

# 配置文件
CONFIGS = $(MAINPATH)/configs/*.json

config: $(CONFIGS)
	mkdir -p config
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

# 平台库
PLATFORMS = $(MAINPATH)/internal/app/collect/cli/libcollect_grpc_cli.so \
			$(MAINPATH)/internal/app/north/cli/libnorth_grpc_cli.so \
			$(MAINPATH)/internal/appmgr/libappmgr.so \
			$(MAINPATH)/internal/pkg/mdbx/libmdbx_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/collect/libcollect_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/common/libcommon_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/north/libnorth_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/tsdb/libtsdb_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/util/libutil_internal_pkg.so \
			$(MAINPATH)/pkg/cmdbapi/libcmdbapi_pkg.so \
			$(MAINPATH)/pkg/error/liberror_pkg.so \
			$(MAINPATH)/pkg/iotransfer/base/libbase_iotransfer_pkg.so \
			$(MAINPATH)/pkg/iotransfer/serial/libserial_iotransfer_pkg.so \
			$(MAINPATH)/pkg/iotransfer/tcp/libtcp_iotransfer_pkg.so \
			$(MAINPATH)/pkg/iotransfer/udp/libudp_iotransfer_pkg.so \
			$(MAINPATH)/pkg/util/archive/tar/libtar_pkg.so \
			$(MAINPATH)/pkg/util/log/liblog_pkg.so \
			$(MAINPATH)/pkg/util/net/http/http_client/libhttp_client_pkg.so \
			$(MAINPATH)/pkg/util/os/libos_pkg.so \
			$(MAINPATH)/pkg/util/strings/libstrings_pkg.so \
			$(MAINPATH)/pkg/util/time/libtime_pkg.so

platform: $(PLATFORMS)
	mkdir -p platform
	$(foreach PLATFORM, $(PLATFORMS), cp -f $(PLATFORM) platform;)

# 三方库
THIRDPARTYS = $(MAINPATH)/third_party/handy/libhandy.so \
			  $(MAINPATH)/third_party/leveldb/build/libleveldb.so* \
			  $(MAINPATH)/third_party/libgo/build/liblibgo.so \
			  $(MAINPATH)/third_party/libmdbx/libmdbx.so \
			  $(MAINPATH)/third_party/stxxl/build/install/lib/libstxxl.so*

third_party: $(THIRDPARTYS)
	rm -rf third_party
	mv -f $(MAINPATH)/third_party/grpc/cmake/build/install/lib third_party
	$(foreach THIRDPARTY, $(THIRDPARTYS), cp -f $(THIRDPARTY) third_party;)

# 应用库
APPS = $(MAINPATH)/internal/app/api/libapi_app.so \
	   $(MAINPATH)/internal/app/collect/libcollect_app.so \
	   $(MAINPATH)/internal/app/grpc/libgrpc_app.so \
	   $(MAINPATH)/internal/app/north/libnorth_app.so \
	   $(MAINPATH)/internal/app/process/libprocess_app.so \
	   $(MAINPATH)/internal/app/tsdb/libtsdb_app.so

app: $(APPS)
	mkdir -p app
	$(foreach APP, $(APPS), cp -f $(APP) app;)

# 驱动库
DRIVERS = $(MAINPATH)/internal/app/collect/drivers/asset/libasset_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/digit/libdigit_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/lecs/liblecs_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/modbus/libmodbus_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/santak/libsantak_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/snmp/libsnmp_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/strategy/libstrategy_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/virtual/libvirtual_driver.so

driver: #$(DRIVERS)
	mkdir -p driver
	#$(foreach DRIVER, $(DRIVERS), cp -f $(DRIVER) driver;)

# 处理库
PROCESSORS = $(MAINPATH)/internal/app/process/processors/thresholdalarm/libthresholdalarm_processor.so

processor: #$(PROCESSORS)
	mkdir -p processor
	#$(foreach PROCESSOR, $(PROCESSORS), cp -f $(PROCESSOR) processor;)

# 点表
METRICS = 

metric: $(METRICS)
	mkdir -p metric
	#$(foreach METRIC, $(METRICS), cp -f $(METRIC) metric;)

# 协议
PROTOCOLS = 

protocol: $(PROTOCOLS)
	mkdir -p protocol
	#$(foreach PROTOCOL, $(PROTOCOLS), cp -f $(PROTOCOL) protocol;)

# 日志
log:
	mkdir -p log

# 测试采集代理
TESTDRIVERS = $(MAINPATH)/test/driver/libtest_driver.so

test: $(TESTDRIVERS)
	mkdir -p driver
	$(foreach TESTDRIVER, $(TESTDRIVERS), cp -f $(TESTDRIVER) driver;)

clean:
	rm -rf $(DIRS)

