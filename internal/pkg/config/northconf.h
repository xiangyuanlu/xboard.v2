#pragma once

#include "internal/pkg/config/datatransitconf.h"
#include "internal/pkg/config/queueconf.h"
#include "internal/pkg/config/threadpoolconf.h"

namespace xbrother {

	//插件管理器配置
	struct PluginMgrConf {
		std::string norths;						//北向代理基础配置（名称、协议、插件文件等）
		std::string protocol_path;				//协议目录
		std::string plugin_path;				//插件目录

		XPACK(O(norths,protocol_path,plugin_path));
	};

	//MDBX存储配置
	struct MDBXConf {
		std::string path;						//db目录

		XPACK(O(path));
	};

	//订阅的所有队列配置
	struct SubscribeConf {
		QueueConf valueQueue;					//测点值队列配置
		QueueConf eventQueue;					//事件队列配置
		int sleepInterval;						//睡眠间隔

		XPACK(O(valueQueue,eventQueue,sleepInterval));
	};

	//北向服务配置，对应north.json
	struct NorthConf {
		PluginMgrConf plugin_manager;
		ThreadPoolConf threadPool;
		MDBXConf mdbx;
		DataTransitConf datatransit;
		SubscribeConf subscribe;

		XPACK(O(plugin_manager,threadPool,mdbx,datatransit,subscribe));
	};

} // namespace xbrother
