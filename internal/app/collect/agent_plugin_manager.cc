#include "agent_plugin_manager.h"

#include <dlfcn.h>

#include "pkg/util/log/log.h"

#include "internal/pkg/config/protocolconf.h"

namespace xbrother {
	namespace xboard {

		AgentPluginManager::PluginManager() {

		}

		AgentPluginManager::~PluginManager() {
			//卸载采集代理插件
			agentToPluginLock_.lock();
			for (auto & ap : agentToPlugin_) {
				if (!ap.second->UnLoad()) {
					Error("Unload plugin {} failed", ap.first);
				}
			}
			agentToPluginLock_.unlock();
		}

		bool AgentPluginManager::Init(const std::string &agentsConfFile, const std::string &protocolPath, const std::string &pluginPath) {
			//解析agents配置文件
			cfg_ = std::make_shared<xbrother::AgentsConf>();
			xpack::json::decode_file(agentsConfFile, *cfg_);

			//从agents配置文件构建协议与采集代理名映射
			for (auto i = cfg_.agents.begin(), index = 0; i != cfg_.agents.end(); i++, index++) {
				if (i->name.empty()) continue;
				agentToAgentsConfIndex[i->name] = index;
				for (auto j = i->protocols.begin(); j != i->protocols.end(); j++) {
					protoToAgentLock_.lock();
					protoToAgent_[*j] = i->name;
					protoToAgentLock_.unlock();
				}
			}

			protocol_path_ = protocolPath;
			plugin_path_ = pluginPath;
			return true;
		}

		bool AgentPluginManager::CreateAgent(const std::string &agentName, std::shared_ptr<Agent> &agent) {
			//根据采集代理名查找采集插件
			bool findPlugin = false;
			std::shared_ptr<IAgentPlugin> plugin;
			agentToPluginLock_.lock();
			auto it = agentToPlugin_.find(agentName);
			if (it != agentToPlugin_.end()) {
				findPlugin = true;
				plugin = it->second;
			}
			agentToPluginLock_.unlock();

			//如果没找到，则初始化采集插件
			if (!findPlugin) {
				if (initPlugin(agentName, plugin)) {
					agentToPluginLock_.lock();
					agentToPlugin_[agentName] = plugin;
					agentToPluginLock_.unlock();
				} else {
					Error("CreateAgent initPlugin {} failed", agentName);
					return false;
				}
			}

			//检查采集插件是否为空
			if (plugin == nullptr) {
				Errorf("CreateAgent {} plugin is null", agentName);
				return false;
			}

			//创建采集代理
			return plugin->CreateAgent(agent);
		}

		bool AgentPluginManager::GetAgentName(const std::string &protocolName, std::string &agentName) {
			//查找协议与采集代理名映射，找到则返回
			{
				std::lock_guard<co_mutex> lock(protoToAgentLock_);
				auto it = protoToAgent_.find(protocolName);
				if (it != protoToAgent_.end()) {
					agentName = it->second;
					return true;
				}
			}

			//如果没找到，则解析对应的协议文件，找到采集代理名
			std::string protocolFile = protocol_path_ + "/" + protocolName + ".json";
			auto cfg = std::make_shared<xbrother::ProtocolConf>();
			xpack::json::decode_file(protocolFile, *cfg);

			//返回采集代理名
			if (cfg->agent.empty()) return false;
			agentName = cfg->agent;

			//更新协议与采集代理名映射
			protoToAgentLock_.lock()
			protoToAgent_[protocolName] = agentName;
			protoToAgentLock_.unlock()
			return true;
		}

		AgentConf * AgentPluginManager::GetAgentConf(const std::string &agentName) {
			auto it = agentToAgentsConfIndex.find(agentName);
			if (it == agentToAgentsConfIndex.end()) {
				return nullptr;
			}
			return &(cfg_->agents[it->second]);
		}

		bool AgentPluginManager::initPlugin(const std::string &agentName, std::shared_ptr<IAgentPlugin> &plugin) {
			//定位采集代理配置
			AgentConf * conf = GetAgentConf(agentName)
			if (conf == nullptr) {
				Error("initPlugin cannot find AgentConf of {}", agentName);
				return false;
			}

			//初始化并加载采集代理插件，传入插件路径及插件配置
			plugin = std::make_shared<IAgentPlugin>(plugin_path_, conf);
			if (!plugin->Load()) {
				Error("initPlugin Load plugin {} {} failed", plugin_path_, agentName);
				rerurn false;
			}

			//检查采集代理插件版本号
			if (plugin->getVersion() != cfg_->agents[it->second].version) {
				Warn("plugin({}) version is inconisitent(given {} read {})",
						cfg_->agents[it->second].plugin, cfg_->agents[it->second].version, plugin->getVersion());
			}

			return true;
		}

	} // namespace xboard
} // namespace xbrother
