#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//grpc服务配置
	struct ServiceConf {
		std::string ip;
		int port;

		XPACK(O(ip,port));
	};

	//产品及版本配置
	struct CommonConf {
		std::string version;
		std::string product;
	
		XPACK(O(version,product));
	};

	//CMDB配置
	struct ResourceConf {
		std::string mode;
		std:::string path;
		std::string ip:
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
		std::string config_ui_path;
		std::string plugin_path;

		XPACK(O(config_ui_path,plugin_path));
	};

	//测点配置表路径
	struct TemplateConf {
		std::string path;
	
		XPACK(O(path));
	};

	//协议配置表路径
	struct ProtocolConf {
		std::string path;
	
		XPACK(O(path));
	};

	//插件配置
	struct PluginConf {
		std::string path;
		std::string agents;
	
		XPACK(O(path,agents));
	};

	//采集服务配置
	struct CollectConf {
		ServiceConf service;
		CommonConf common;
		ResourceConf resource;
		AgentMgrConf agent_manager;
		TemplateConf tmpl;
		ProtocolConf protocol;
		PluginConf plugin;

		XPACK(O(common,auth,resource,agent_manager),A(tmpl,"template"),O(protocol,plugin));
	};

} // namespace xbrother
