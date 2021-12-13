#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//日志配置
	struct LoggerConf {
		std::string dir;		//日志目录
		std::string run;		//运行日志
		std::string debug;		//调试日志
		int count;				//日志文件数量
		int size;				//日志文件大小
		std::string unit;		//日志文件大小单位
		std::string level;		//日志级别

		XPACK(O(dir,run,debug,count,size,unit,level));
	};

	//APP配置
	struct AppConf {
		bool flag;				//特殊标志（比如策略APP订阅数据）
		std::string conf;		//APP服务配置文件

		XPACK(O(flag,conf));
	};

	//xboard配置文件，包括日志配置和APP配置文件的描述
	//其中APP可以包括策略、采集、API、北向、TSDB
	struct XBoardConf {
		LoggerConf logger;
		int minThreadNumber;
		int maxThreadNumber;
		AppConf strategy;		//策略配置文件
		AppConf collect;		//采集配置文件
		AppConf api;			//API配置文件
		AppConf north;			//北向配置文件
		AppConf tsdb;			//TSDB配置文件
		AppConf grpc;			//grpc配置文件

		XPACK(O(logger,minThreadNumber,maxThreadNumber,strategy,collect,api,north,xtsd,grpc));
	};

} // namespace xbrother
