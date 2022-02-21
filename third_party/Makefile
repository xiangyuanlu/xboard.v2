# 指定根目录
CURPATH := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
MAINPATH := $(realpath $(CURPATH)/../)

# 引用根目录定义
include $(MAINPATH)/define.mk

#-----------------------主要编译参数------------------------------#

# 指定头文件目录
INC = -I$(MAINPATH)

# 优先编译和排除子目录，优先编译子目录会优先编译，排除子目录不编译
PRICOMPILEDIRS = 
EXCLUDEDIRS = cmdline libgonet ThreadPool spdlog xpack abseil-cpp lua-5.3.6 OpenXLSX-0.3.3 snmp++-3.4.8 sol2-3.2.2 tinyexpr-0.1.0 openssl-1.1.1k

# 二进制目标结果及依赖
BIN = 
BIN_OBJS = 
BIN_LIBS = 

# 静态库目标结果及依赖
STATICLIB = 
STATICLIB_OBJS = 

# 动态库目标结果及依赖
DYNAMICLIB = 
DYNAMICLIB_OBJS = 

#-----------------------主要编译参数------------------------------#

# 引用根目录规则
include $(MAINPATH)/rule.mk
