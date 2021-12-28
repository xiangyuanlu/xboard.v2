#pragma once

#include <string>
#include <memory>
#include <unordered_map>

#include "internal/pkg/config/agentsconf.h"

#include "agent_plugin.h"
#include "agent_impl.h"

namespace xbrother {
	namespace xboard {

		class AgentPluginManager {
			public:
				AgentPluginManager();

				~AgentPluginManager();

				//初始化采集插件管理器
				//--agentsConfFile采集代理基础配置（名称、协议、插件文件等）
				//--protocolPath和pluginPath分别是协议和插件目录
				bool Init(const std::string &agentsConfFile, const std::string &protocolPath, const std::string &pluginPath);

				//根据采集代理名创建采集代理
				//--agentName采集代理名称
				//--agent返回的采集代理
				bool CreateAgent(const std::string &agentName, std::shared_ptr<Agent> &agent);

				//根据协议找到采集代理名
				//--protocolName协议名称
				//--agentName采集代理名称
				bool GetAgentName(const std::string &protocolName, std::string &agentName);

				//根据采集代理名找到对应的采集代理配置
				//--agentName采集代理名称
				AgentConf * GetAgentConf(const std::string &agentName);

			private:
				std::shared_ptr<xbrother::AgentsConf> cfg_;										//agents配置
				std::unordered_map<std::string, int> agentToAgentsConfIndex;					//采集代理名与AgentsConf索引映射
				std::string protocol_path_;														//协议路径
				std::string plugin_path_;														//插件路径
				std::unordered_map<std::string, std::string> protoToAgent_;						//协议与采集代理名映射
				std::unordered_map<std::string, std::shared_ptr<IAgentPlugin>> agentToPlugin_;	//采集代理名与插件映射
				co_mutex protoToAgentLock_, agentToPluginLock_;									//上面两个映射互斥锁

				//根据采集代理名初始化并加载采集代理插件
				bool initPlugin(const std::string &agentName, std::shared_ptr<IAgentPlugin> &plugin);
		};

	} // namespace xboard
} // namespace xbrother
