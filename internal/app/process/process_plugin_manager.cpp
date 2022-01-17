#include "internal/app/process/process_plugin_manager.h"
#include "internal/app/process/process_plugin_so.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		ProcessPluginManager::ProcessPluginManager() {
		}

		ProcessPluginManager::~ProcessPluginManager() {
			//卸载处理器插件
			int ret = 0;
			processToPluginLock_.lock();
			for (auto & pp : processToPlugin_) {
				ret = pp.second->UnLoad();
				if (ret != SUCCESS_X) {
					Error("Unload plugin {} failed:{}", pp.first, getErrMsg(ret));
				}
			}
			processToPluginLock_.unlock();
		}

		int ProcessPluginManager::Init(const std::string &processorsConfFile, const std::string &pluginPath) {
			//解析处理器配置文件
			cfg_ = std::make_shared<ProcessorsConf>();
			xpack::json::decode_file(processorsConfFile, *cfg_);

			//从处理器配置文件构建处理器名与配置索引映射
			int index = 0;
			for (auto i = cfg_->processors.begin(); i != cfg_->processors.end(); i++, index++) {
				if (i->name.empty()) continue;
				processToProcessorConfIndex[i->name] = index;
			}

			plugin_path_ = pluginPath;
			return SUCCESS_X;
		}

		int ProcessPluginManager::CreateProcessor(const std::string &processorName, std::shared_ptr<Processor> &processor) {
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
			int ret = 0;
			if (!findPlugin) {
				ret = initPlugin(processorName, plugin);
				if (ret != SUCCESS_X) {
					Error("initPlugin processorName:{} failed:{}", processorName, getErrMsg(ret));
					return ret;
				}

				processToPluginLock_.lock();
				processToPlugin_[processorName] = plugin;
				processToPluginLock_.unlock();
			}

			//检查处理器插件是否为空
			if (plugin == nullptr) {
				Error("processorName:{} plugin is null", processorName);
				return NOT_EXIST_ERROR;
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

		int ProcessPluginManager::initPlugin(const std::string &processorName, std::shared_ptr<IProcessPlugin> &plugin) {
			//定位处理器配置
			ProcessorConf * conf = GetProcessorConf(processorName);
			if (conf == nullptr) {
				Error("cannot find ProcessorConf of {}", processorName);
				return NOT_EXIST_ERROR;
			}

			//初始化并加载处理器插件，传入插件路径及插件配置
			int ret = 0;
			if (conf->path == "local") {
				plugin = std::make_shared<SoProcessPlugin>(plugin_path_, conf);
				ret = plugin->Load();
			//} else if (conf->path == "remote") {
			//	plugin = std::make_shared<RpcProcessPlugin>(plugin_path_, conf);
			//	ret = plugin->Load();
			} else {
				Error("process plugin conf path:{} is not supported", conf->path);
				return PARAMS_ERROR;
			}

			if (ret != SUCCESS_X) {
				Error("Load plugin pluginPath:{} processorName:{} failed:{}",
						plugin_path_, processorName, getErrMsg(ret));
				return ret;
			}

			//检查处理器插件版本号
			//if (plugin->GetVersion() != cfg_->processors[it->second].version) {
			//	Warn("plugin({}) version is inconisitent(given {} read {})",
			//			cfg_->processors[it->second].plugin, cfg_->processors[it->second].version, plugin->getVersion());
			//}

			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother
