#include <dlfcn.h>

#include "internal/app/north/north_plugin_manager.h"
#include "internal/app/north/north_plugin_so.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

#include "internal/pkg/env/env.h"
#include "configs/config_json.h"

//#include "internal/pkg/config/protocolconf.h"

namespace xbrother {
	namespace xboard {

		NorthPluginManager::NorthPluginManager() {
		}

		NorthPluginManager::~NorthPluginManager() {
		}

		int NorthPluginManager::Init(const std::string &northsConfFile, const std::string &protocolPath, const std::string &pluginPath) {
			//根据环境配置组合生成norths配置
			xbrother::EnvVar::GetInstance()->CombineConf<NorthorsConf>(northsConfFile, norths_json, cfg_);

			//从norths配置文件构建协议与北向代理名映射
			int index = 0;
			for (auto i = cfg_->norths.begin(); i != cfg_->norths.end(); i++, index++) {
				if (i->name.empty()) continue;
				northToNorthsConfIndex[i->name] = index;
				for (auto j = i->protocols.begin(); j != i->protocols.end(); j++) {
					protoToNorthLock_.lock();
					protoToNorth_[*j] = i->name;
					protoToNorthLock_.unlock();
				}
			}

			protocol_path_ = protocolPath;
			plugin_path_ = pluginPath;
			return SUCCESS_X;
		}

		int NorthPluginManager::CreateNorth(const std::string &northName, std::shared_ptr<Northor> &northor) {
			//根据北向代理名查找北向插件
			bool findPlugin = false;
			std::shared_ptr<INorthPlugin> plugin;
			northToPluginLock_.lock();
			auto it = northToPlugin_.find(northName);
			if (it != northToPlugin_.end()) {
				findPlugin = true;
				plugin = it->second;
			}
			northToPluginLock_.unlock();

			//如果没找到，则初始化北向插件
			int ret = 0;
			if (!findPlugin) {
				ret = initPlugin(northName, plugin);
				if (ret != SUCCESS_X) {
					Error("initPlugin northName:{} failed:{}", northName, getErrMsg(ret));
					return ret;
				}

				northToPluginLock_.lock();
				northToPlugin_[northName] = plugin;
				northToPluginLock_.unlock();
			}

			//检查北向插件是否为空
			if (plugin == nullptr) {
				Error("northName:{} plugin is null", northName);
				return NOT_EXIST_ERROR;
			}

			//创建北向代理
			return plugin->CreateNorth(northor);
		}

		int NorthPluginManager::GetNorthName(const std::string &protocolName, std::string &northName) {
			//查找协议与北向代理名映射，找到则返回
			{
				std::lock_guard<std::mutex> lock(protoToNorthLock_);
				auto it = protoToNorth_.find(protocolName);
				if (it != protoToNorth_.end()) {
					northName = it->second;
					return SUCCESS_X;
				}
			}

			//如果没找到，则解析对应的协议文件，找到北向代理名
			//std::string protocolFile = protocol_path_ + "/" + protocolName + ".json";
			//auto cfg = std::make_shared<xbrother::ProtocolConf>();
			//xpack::json::decode_file(protocolFile, *cfg);

			//返回北向代理名
			//if (cfg->north.empty()) return FORMAT_ERROR;
			//northName = cfg->north;

			//更新协议与北向代理名映射
			//protoToNorthLock_.lock();
			//protoToNorth_[protocolName] = northName;
			//protoToNorthLock_.unlock();
			return SUCCESS_X;
		}

		NorthorConf * NorthPluginManager::GetNorthorConfByNorthName(const std::string &northName) {
			auto it = northToNorthsConfIndex.find(northName);
			if (it == northToNorthsConfIndex.end()) {
				return nullptr;
			}
			return &(cfg_->norths[it->second]);
		}

		NorthorConf * NorthPluginManager::GetNorthorConfByProtocolName(const std::string &protocolName) {
			std::string northName;
			GetNorthName(protocolName, northName);
			return GetNorthorConfByNorthName(northName);
		}

		int NorthPluginManager::initPlugin(const std::string &northName, std::shared_ptr<INorthPlugin> &plugin) {
			//定位北向代理配置
			NorthorConf * conf = GetNorthorConfByNorthName(northName);
			if (conf == nullptr) {
				Error("cannot find NorthorConf of {}", northName);
				return NOT_EXIST_ERROR;
			}

			//根据访问途径不同，选取不同的北向代理插件
			int ret = 0;
			if (conf->path == "local") {
				plugin = std::make_shared<SoNorthPlugin>(plugin_path_, conf);
			//} else if (conf->path == "remote") {
			//	plugin = std::make_shared<RpcNorthPlugin>(plugin_path_, conf);
			} else {
				Error("north plugin conf path:{} is not supported", conf->path);
				return PARAMS_ERROR;
			}

			//加载北向代理插件
			ret = plugin->Load();
			if (ret != SUCCESS_X) {
				Error("Load plugin pluginPath:{} northName:{} failed:{}",
						plugin_path_, northName, getErrMsg(ret));
				return ret;
			}

			//检查北向代理插件版本号
			//if (plugin->getVersion() != cfg_->norths[it->second].version) {
			//	Warn("plugin({}) version is inconisitent(given {} read {})",
			//			cfg_->norths[it->second].plugin, cfg_->norths[it->second].version, plugin->getVersion());
			//}

			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother
