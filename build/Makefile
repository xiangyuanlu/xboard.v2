# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#--------------------------构建总目标--------------------------#
# 安装包目录结构
DIRS = bin config platform third_party app driver northor processor metric protocol log

# 遍历安装包各目录
all: $(DIRS)


#--------------------------二进制构建目标--------------------------#
# 二进制和启停脚本
BINS = $(MAINPATH)/cmd/xboard/xboard.v2 \
	   $(MAINPATH)/init/xboardConsole

# 拷贝二进制和Console文件
bin: $(BINS)
	@mkdir -p bin
	@cp -f $(MAINPATH)/cmd/xboard/xboard.v2 bin
	@cp -f $(MAINPATH)/init/xboardConsole bin
	@sed -i 's#^MAINPATH=.*#MAINPATH=$(CURPATH)#' bin/xboardConsole 
	@chmod +x bin/*
	@echo "create bin success"


#--------------------------配置文件构建目标--------------------------#
# 配置文件
CONFIGS = $(MAINPATH)/configs/*.json

# 调整配置文件
config: $(CONFIGS)
	@mkdir -p config
	# @cp -f $(MAINPATH)/configs/agents.json config/agents.json
	# @sed -i 's#"updated_at":.*#"updated_at": '`date +%s`',#g' config/agents.json
	# @sed -i 's#"version":.*#"version": "0.0.1",#g' config/agents.json
	# @cp -f $(MAINPATH)/configs/api.json config/api.json
	# @cp -f $(MAINPATH)/configs/collect.json config/collect.json
	# @sed -i 's#"agents":.*#"agents": "$(CURPATH)/config/agents.json",#' config/collect.json
	# @sed -i 's#"template_path":.*#"template_path": "$(CURPATH)/drivers",#' config/collect.json
	# @sed -i 's#"protocol_path":.*#"protocol_path": "$(CURPATH)/protocol",#' config/collect.json
	# @sed -i 's#"plugin_path":.*#"plugin_path": "$(CURPATH)/plugins",#' config/collect.json
	# @cp -f $(MAINPATH)/configs/grpc.json config/grpc.json
	# @cp -f $(MAINPATH)/configs/north.json config/north.json
	# @cp -f $(MAINPATH)/configs/process.json config/process.json
	# @sed -i 's#"processors": ".*#"processors": "$(CURPATH)/config/processors.json",#' config/process.json
	# @sed -i 's#"plugin_path":.*#"plugin_path": "$(CURPATH)/plugins"#' config/process.json
	# @cp -f $(MAINPATH)/configs/processors.json config/processors.json
	# @sed -i 's#"updated_at":.*#"updated_at": '`date +%s`'#g' config/processors.json
	# @sed -i 's#"version":.*#"version": "0.0.1",#g' config/processors.json
	# @cp -f $(MAINPATH)/configs/resources.json config/resources.json
	# @cp -f $(MAINPATH)/configs/strategy.json config/strategy.json
	# @cp -f $(MAINPATH)/configs/tsdb.json config/tsdb.json
	# @cp -f $(MAINPATH)/configs/watchdog.json config/watchdog.json
	# @cp -f $(MAINPATH)/configs/xboard.json config/xboard.json
	# @sed -i 's#"dir":.*#"dir": "$(CURPATH)/log",#' config/xboard.json
	# @sed -i 's#"conf": ".*/\([^/]*\)#"conf": "$(CURPATH)/config/\1#' config/xboard.json
	@echo "create config success"


#--------------------------平台库构建目标--------------------------#
# 平台库
PLATFORMS = $(MAINPATH)/internal/appmgr/libappmgr.so \
			$(MAINPATH)/internal/pkg/mdbx/libmdbx_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/collect/libcollect_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/common/libcommon_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/north/libnorth_proto_internal_pkg.so \
			$(MAINPATH)/internal/pkg/proto/strategy/libstrategy_proto_internal_pkg.so \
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
			$(MAINPATH)/pkg/util/net/url/liburl_pkg.so \
			$(MAINPATH)/pkg/util/os/libos_pkg.so \
			$(MAINPATH)/pkg/util/strings/libstrings_pkg.so \
			$(MAINPATH)/pkg/util/time/libtime_pkg.so

ifeq ($(ENABLEGRPC), enable)
	PLATFORMS += $(MAINPATH)/internal/app/collect/cli/libcollect_grpc_cli.so \
				 $(MAINPATH)/internal/app/north/cli/libnorth_grpc_cli.so
endif

# 拷贝平台库
platform: $(PLATFORMS)
	@mkdir -p platform
	@for PLATFORM in $(PLATFORMS); do \
		cp -f $$PLATFORM platform; \
	done
	@echo "create platform success"


#--------------------------三方库构建目标--------------------------#
# 三方库
THIRDPARTYS = $(MAINPATH)/third_party/grpc/cmake/build/third_party/protobuf/libprotobuf-lite.so \
			  $(MAINPATH)/third_party/handy/libhandy.so \
			  $(MAINPATH)/third_party/leveldb/build/libleveldb.so \
			  $(MAINPATH)/third_party/libmdbx/libmdbx.so \
			  $(MAINPATH)/third_party/snappy/build/libsnappy.so \
			  $(MAINPATH)/third_party/sqlite/build/install/lib/libsqlite3.so.0 \
			  $(MAINPATH)/third_party/stxxl/build/install/lib/libstxxl.so

ifeq ($(ENABLEGRPC), enable)
	THIRDPARTYS += $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libgrpc++.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libgrpc.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libaddress_sorting.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libre2.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libupb.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libcares.a \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libz.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libgpr.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libssl.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libcrypto.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_raw_hash_set.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_hashtablez_sampler.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_hash.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_city.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_low_level_hash.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_distributions.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_seed_sequences.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_pool_urbg.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_randen.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_randen_hwaes.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_randen_hwaes_impl.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_randen_slow.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_platform.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_internal_seed_material.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_random_seed_gen_exception.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_statusor.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_status.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_cord.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_cordz_info.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_cord_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_cordz_functions.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_exponential_biased.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_cordz_handle.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_bad_optional_access.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_str_format_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_synchronization.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_graphcycles_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_stacktrace.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_symbolize.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_debugging_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_demangle_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_malloc_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_time.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_civil_time.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_strings.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_strings_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_base.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_spinlock_wait.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_int128.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_throw_delegate.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_time_zone.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_bad_variant_access.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_raw_logging_internal.so \
				   $(MAINPATH)/third_party/grpc/cmake/build/install/lib/libabsl_log_severity.so
endif

ifeq ($(ENABLELIBGO), enable)
	THIRDPARTYS += $(MAINPATH)/third_party/libgo/build/liblibgo.so
endif

ifeq ($(ENABLETCMALLOC), enable)
	THIRDPARTYS += $(MAINPATH)/third_party/gperftools/build/install/lib/libtcmalloc_minimal.so.4
endif

# 拷贝三方库，软链和部分情况特殊考虑
third_party: $(THIRDPARTYS)
	@mkdir -p third_party
	@for THIRDPARTY in $(THIRDPARTYS); do \
		dir=`dirname $$THIRDPARTY`; \
		symbol=`readlink $$THIRDPARTY`; \
		special=`echo $$symbol | grep "libsqlite3\|libtcmalloc" | wc -l`; \
		if [ -z $$symbol ]; then \
			cp -f $$THIRDPARTY third_party; \
		elif [ $$special -ne 0 ]; then \
			cp -f $$THIRDPARTY third_party; \
		else \
			cp -f $$dir/$$symbol third_party; \
		fi; \
	done
	@echo "create third_party success"


#--------------------------应用库构建目标--------------------------#
# 应用库
APPS = $(MAINPATH)/internal/app/api/libapi_app.so \
	   $(MAINPATH)/internal/app/collect/libcollect_app.so \
	   $(MAINPATH)/internal/app/north/libnorth_app.so \
	   $(MAINPATH)/internal/app/process/libprocess_app.so \
	   $(MAINPATH)/internal/app/strategy/libstrategy_app.so \
	   $(MAINPATH)/internal/app/tsdb/libtsdb_app.so

ifeq ($(ENABLEGRPC), enable)
	APPS += $(MAINPATH)/internal/app/grpc/libgrpc_app.so
endif

# 拷贝应用库
app: $(APPS)
	@mkdir -p app
	@for APP in $(APPS); do \
		cp -f $$APP app; \
	done
	@echo "create app success"


#--------------------------南向代理库构建目标--------------------------#
# 南向代理库
DRIVERS = $(MAINPATH)/internal/app/collect/drivers/asset/libasset_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/digit/libdigit_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/lecs/liblecs_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/modbus/libmodbus_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/santak/libsantak_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/snmp/libsnmp_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/strategy/libstrategy_driver.so \
		  $(MAINPATH)/internal/app/collect/drivers/virtual/libvirtual_driver.so

# 拷贝南向代理库
driver: #$(DRIVERS)
	@mkdir -p driver
	#@for DRIVER in $(DRIVERS); do \
	#	cp -f $$DRIVER driver; \
	#done
	@echo "create driver success"


#--------------------------北向代理库构建目标--------------------------#
# 北向代理库
NORTHORS = $(MAINPATH)/internal/app/north/northors/104/lib104_northor.so \
		   $(MAINPATH)/internal/app/north/northors/61850/lib61850_northor.so \
		   $(MAINPATH)/internal/app/north/northors/b/libb_northor.so \
		   $(MAINPATH)/internal/app/north/northors/c/libc_northor.so \
		   $(MAINPATH)/internal/app/north/northors/modbusTCP/libmodbusTCP_northor.so \
		   $(MAINPATH)/internal/app/north/northors/mqtt/libmqtt_northor.so \
		   $(MAINPATH)/internal/app/north/northors/nsq/libnsq_northor.so \
		   $(MAINPATH)/internal/app/north/northors/odcc/libodcc_northor.so \
		   $(MAINPATH)/internal/app/north/northors/snmp/libsnmp_northor.so \
		   $(MAINPATH)/internal/app/north/northors/xbrother/libxbrother_northor.so

# 拷贝北向代理库
northor: #$(NORTHORS)
	@mkdir -p northor
	#@for NORTHOR in $(NORTHORS); do \
	#	cp -f $$NORTHOR northor; \
	#done
	@echo "create northor success"


#--------------------------数据处理库构建目标--------------------------#
# 数据处理库
PROCESSORS = $(MAINPATH)/internal/app/process/processors/thresholdalarm/libthresholdalarm_processor.so

# 拷贝数据处理库
processor: #$(PROCESSORS)
	@mkdir -p processor
	#@for PROCESSOR in $(PROCESSORS); do \
	#	cp -f $$PROCESSOR processor; \
	#done
	@echo "create processor success"


#--------------------------驱动内容库构建目标--------------------------#
# 点表
METRICS = 

# 拷贝点表
metric: $(METRICS)
	@mkdir -p metric
	#@for METRIC in $(METRICS); do \
	#	cp -f $$METRIC metric; \
	#done
	@echo "create metric success"


#--------------------------协议内容库构建目标--------------------------#
# 协议
PROTOCOLS = 

# 拷贝协议
protocol: $(PROTOCOLS)
	@mkdir -p protocol
	#@for PROTOCOL in $(PROTOCOLS); do \
	#	cp -f $$PROTOCOL protocol; \
	#done
	@echo "create protocol success"


#--------------------------日志相关构建目标--------------------------#
# 日志
log:
	@mkdir -p log
	@echo "create log success"


#--------------------------测试相关构建目标--------------------------#
# 测试采集代理
TESTDRIVERS = $(MAINPATH)/test/driver/libtest_driver.so

# 拷贝采集代理
test: $(TESTDRIVERS)
	@mkdir -p driver
	@for TESTDRIVER in @(TESTDRIVERS); do \
		cp -f $$TESTDRIVER driver; \
	done
	@echo "create test success"


#--------------------------清理总目标--------------------------#
# 删除各个目录
clean:
	rm -rf $(DIRS)
