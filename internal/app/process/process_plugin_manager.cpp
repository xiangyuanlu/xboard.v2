#include "process_plugin_manager.h"

namespace xbrother {
	namespace xboard {

		ProcessPluginManager::ProcessPluginManager() {
		
		}

		ProcessPluginManager::~ProcessPluginManager() {
			//卸载处理器插件
			processToPluginLock_.lock();
			for (auto & pp : processToPlugin_) {
				if (!pp.second->UnLoad()) {
					Error("Unload plugin {} failed", pp.first);
				}
			}
			processToPluginLock_.unlock();
		}

		bool ProcessPluginManager::Init(const std::string &processorsConfFile, const std::string &pluginPath) {
			//解析处理器配置文件
			cfg_ = std::make_shared<ProcessorsConf>();
			xpack::json::decode_file(processorsConfFile, *cfg_);

			//从处理器配置文件构建处理器名与配置索引映射
			for (auto i = cfg_->processors.begin(), index = 0; i != cfg_->processors.end(); i++, index++) {
				if (i->name.empty()) continue;
				processToProcessorConfIndex[i->name] = index;
			}

			plugin_path_ = pluginPath;
			return true;
		}

		bool ProcessPluginManager::CreateProcessor(const std::string &processorName, std::shared_ptr<Processor> &processor) {
			//根据处理器名查找处理器插件
			bool findPlugin = false;
			std::shared_ptr<IProcessPlugin> plugin;
			processToPluginLock_.lock();
			auto it = processToPlugin_.find(processorName);
			if (it != processToPlugin_.end()) {
				findPlugin = true;
				plugin = it->second;
			}
			processToPluginLock_.unlock();

			//如果没找到，则初始化处理器插件
			if (!findPlugin) {
				if (initPlugin(processorName, plugin)) {
					processToPluginLock_.lock();
					processToPlugin_[processorName] = plugin;
					processToPluginLock_.unlock();
				} else {
					Error("CreateProcessor initPlugin {} failed", processorName);
					return false;
				}
			}

			//检查处理器插件是否为空
			if (plugin == nullptr) {
				Error("CreateProcessor {} plugin is null", processorName);
				return false;
			}

			//创建处理器插件
			return plugin->CreateProcessor(processor);
		}

		ProcessorConf * ProcessPluginManager::GetProcessorConf(const std::string &processorName) {
			auto it = processToProcessorConfIndex.find(processorName);
			if (it == processToProcessorConfIndex.end()) {
				return nullptr;
			}
			return &(cfg_->processors[it->second]);
		}

		std::shared_ptr<ProcessorsConf> ProcessPluginManager::GetProcessorsConf() {
			return cfg_;
		}

		bool ProcessPluginManager::initPlugin(const std::string &processorName, std::shared_ptr<IProcessPlugin> &plugin) {
			//定位处理器配置
			ProcessorConf * conf = GetProcessorConf(processorName)
			if (conf == nullptr) {
				Error("initPlugin cannot find ProcessorConf of {}", processorName);
				return false;
			}

			//初始化并加载处理器插件，传入插件路径及插件配置
			plugin = std::make_shared<IProcessPlugin>(plugin_path_, conf);
			if (!plugin->Load()) {
				Error("initPlugin Load plugin {} {} failed", plugin_path_, processorName);
				rerurn false;
			}

			//检查处理器插件版本号
			if (plugin->GetVersion() != cfg_->processors[it->second].version) {
				Warn("plugin({}) version is inconisitent(given {} read {})",
						cfg_->processors[it->second].plugin, cfg_->processors[it->second].version, plugin->getVersion());
			}

			return true;
		}


	} //xboard
} //xbrother
