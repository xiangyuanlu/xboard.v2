#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//产品及版本配置
	struct CommonConf {
		std::string version;
		std::string product;
	
		XPACK(O(version,product));
	};

	//CMDB配置
	struct ResourceConf {
		std::string mode;
		std::string path;
		std::string ip;
		int port;
		int retry_times;
		int timeout;
		int per_count;
		std::string list_uri;
		std::string info_uri;
		std::string count_uri;

		XPACK(O(mode,path,ip,port,retry_times,timeout,per_count,list_uri,info_uri,count_uri));
	};

	//AgentManger配置
	struct AgentMgrConf {
		std::string agents;			//采集代理基础配置（名称、协议、插件文件等）
		std::string template_path;	//点表目录
		std::string protocol_path;	//协议目录
		std::string plugin_path;	//插件目录
		std::string virtual_path;	//虚拟设备目录

		XPACK(O(agents,template_path,protocol_path,plugin_path,virtual_path));
	};

	//采集服务配置，对应collect.json
	struct CollectConf {
		int minThreadNumber;
		int maxThreadNumber;
		CommonConf common;
		ResourceConf resource;
		AgentMgrConf agent_manager;

		XPACK(O(minThreadNumber,maxThreadNumber,common,resource,agent_manager));
	};

} // namespace xbrother
