# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#-----------------------主要编译参数------------------------------#

# 指定头文件目录
INC = -I$(MAINPATH) -I$(MAINPATH)/third_party/grpc/cmake/build/install/include  -I$(MAINPATH)/third_party/cinatra-0.1.0/include  -I$(MAINPATH)/third_party/asio-1.18.2/include 


CFLAGS  				= -fPIC -Wall

#默认CXX编译参数
CXXFLAGS  				= -std=c++17 -fPIC -Wall -DASIO_STANDALONE
# 优先编译和排除子目录，优先编译子目录会优先编译，排除子目录不编译
PRICOMPILEDIRS = 
EXCLUDEDIRS = 

# 二进制目标结果及依赖
BIN = 
BIN_OBJS = 
BIN_LIBS = 

# 静态库目标结果及依赖
STATICLIB = 
STATICLIB_OBJS = 

# 动态库目标结果及依赖
DYNAMICLIB = libcmdbapi_pkg.so
DYNAMICLIB_OBJS = cm_http.o cm_http_ke.o cmjson.o resource.o resource_helper.o
DYNAMICLIB_LIBS = -L$(MAINPATH)/pkg/util/strings -lstrings_pkg \
				  -L$(MAINPATH)/pkg/util/net/http/http_client -lhttp_client_pkg

ifeq ($(ENABLEGRPC), enable)
	DYNAMICLIB_OBJS += xcmdb.pb.o xcmdb.grpc.pb.o cm_grpc.o
	DYNAMICLIB_LIBS += -L$(MAINPATH)/third_party/grpc/cmake/build \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/base \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/container \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/debugging \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/hash \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/numeric \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/profiling \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/random \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/status \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/strings \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/synchronization \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/time \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/abseil-cpp/absl/types \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/boringssl-with-bazel \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/cares/cares/lib \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/protobuf \
					   -L$(MAINPATH)/third_party/grpc/cmake/build/third_party/re2 \
					   -lprotobuf -lgrpc++ -lgrpc -laddress_sorting -lre2 -lupb -lcares -lz -lgpr -lssl -lcrypto \
					   -labsl_raw_hash_set -labsl_hashtablez_sampler -labsl_hash -labsl_city -labsl_low_level_hash \
					   -labsl_random_distributions -labsl_random_seed_sequences -labsl_random_internal_pool_urbg \
					   -labsl_random_internal_randen -labsl_random_internal_randen_hwaes -labsl_random_internal_randen_hwaes_impl \
					   -labsl_random_internal_randen_slow -labsl_random_internal_platform -labsl_random_internal_seed_material \
					   -labsl_random_seed_gen_exception -labsl_statusor -labsl_status -labsl_cord -labsl_cordz_info \
					   -labsl_cord_internal -labsl_cordz_functions -labsl_exponential_biased -labsl_cordz_handle \
					   -labsl_bad_optional_access -labsl_str_format_internal -labsl_synchronization -labsl_graphcycles_internal \
					   -labsl_stacktrace -labsl_symbolize -labsl_debugging_internal -labsl_demangle_internal -labsl_malloc_internal \
					   -labsl_time -labsl_civil_time -labsl_strings -labsl_strings_internal -lrt -labsl_base -labsl_spinlock_wait \
					   -labsl_int128 -labsl_throw_delegate -labsl_time_zone -labsl_bad_variant_access -labsl_raw_logging_internal -labsl_log_severity
endif

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
