#pragma once

#include <vector>
#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//一个采集代理配置
	struct AgentConf {
		std::string name;					//采集代理名称
		std::string desc;					//采集代理描述
		std::string plugin;					//采集代理插件文件
		std::string version;				//采集代理版本
		int64_t updated_at;					//最后一次更新时间
		std::vector<std::string> protocols;	//协议种类
		std::string path;					//访问途径，local对应so，remote对应子进程

		XPACK(O(name,desc,plugin,version,updated_at,protocols,path));
	};

	//一组采集代理配置，对应agents.json
	struct AgentsConf {
		std::vector<AgentConf> agents;

		XPACK(O(agents));
	};

} // namespace xbrother
