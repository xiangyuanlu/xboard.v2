#pragma once

#include <string>

#include "third_party/xpack/json.h"

#include "internal/pkg/config/datatransitconf.h"

namespace xbrother {

	//插件管理器配置
	struct PluginMgrConf {
		std::string norths;				//北向代理基础配置（名称、协议、插件文件等）
		std::string protocol_path;		//协议目录
		std::string plugin_path;		//插件目录

		XPACK(O(norths,protocol_path,plugin_path));
	};

	//MDBX存储配置
	struct MDBXConf {
		std::string path;				//db目录

		XPACK(O(path));
	};

	//订阅的队列配置
	struct SubscribeQueueConf {
		std::string valueQueue;
		std::string eventQueue;
		int sleepInterval;

		XPACK(O(valueQueue,eventQueue,sleepInterval));
	};

	//北向服务配置，对应north.json
	struct NorthConf {
		PluginMgrConf plugin_manager;
		MDBXConf mdbx;
		DataTransitConf datatransit;
		SubscribeQueueConf subscribeQueue;

		XPACK(O(plugin_manager,mdbx,datatransit,subscribeQueue));
	};

} // namespace xbrother
