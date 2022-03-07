#include "internal/appmgr/app_plugin_manager.h"
#include "internal/appmgr/app_plugin_so.h"

#include "internal/pkg/env/env.h"
#include "configs/config_json.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		AppPluginManager::AppPluginManager() {
		}

		AppPluginManager::~AppPluginManager() {
		}

		int AppPluginManager::Init(const std::string &appsConfFile, const std::string &pluginPath) {
			//根据环境配置组合生成app管理器配置
			xbrother::EnvVar::GetInstance()->CombineConf<AppsConf>(appsConfFile, apps_json, cfg_);

			//从APP配置文件构建APP名与配置索引映射
			int index = 0;
			for (auto i = cfg_->apps.begin(); i != cfg_->apps.end(); i++, index++) {
				if (i->name.empty() || !i->enable) continue;
				appToAppConfIndex[i->name] = index;
			}

			plugin_path_ = pluginPath;
			return SUCCESS_X;
		}

		int AppPluginManager::CreateApp(const std::string &appName, std::shared_ptr<IApp> &app) {
			//根据APP名查找APP插件
			bool findPlugin = false;
			std::shared_ptr<IAppPlugin> plugin;
			appToPluginLock_.lock();
			auto it = appToPlugin_.find(appName);
			if (it != appToPlugin_.end()) {
				findPlugin = true;
				plugin = it->second;
			}
			appToPluginLock_.unlock();

			//如果没找到，则初始化APP插件
			int ret = 0;
			if (!findPlugin) {
				ret = initPlugin(appName, plugin);
				if (ret != SUCCESS_X) {
					Error("initPlugin appName:{} failed:{}", appName, getErrMsg(ret));
					return ret;
				}

				appToPluginLock_.lock();
				appToPlugin_[appName] = plugin;
				appToPluginLock_.unlock();
			}

			//检查APP插件是否为空
			if (plugin == nullptr) {
				Error("appName:{} plugin is null", appName);
				return NOT_EXIST_ERROR;
			}

			//创建APP插件
			return plugin->CreateApp(app);
		}

		AppConf * AppPluginManager::GetAppConf(const std::string &appName) {
			auto it = appToAppConfIndex.find(appName);
			if (it == appToAppConfIndex.end()) {
				return nullptr;
			}
			return &(cfg_->apps[it->second]);
		}

		std::shared_ptr<AppsConf> AppPluginManager::GetAppsConf() {
			return cfg_;
		}

		int AppPluginManager::initPlugin(const std::string &appName, std::shared_ptr<IAppPlugin> &plugin) {
			//定位APP配置
			AppConf * conf = GetAppConf(appName);
			if (conf == nullptr) {
				Error("cannot find AppConf of {}", appName);
				return NOT_EXIST_ERROR;
			}

			//根据访问途径不同，选取不同的APP插件
			int ret = 0;
			if (conf->path == "local") {
				plugin = std::make_shared<SoAppPlugin>(plugin_path_, conf);
			//} else if (conf->path == "remote") {
			//	plugin = std::make_shared<RpcAppPlugin>(plugin_path_, conf);
			} else {
				Error("app plugin conf path:{} is not supported", conf->path);
				return PARAMS_ERROR;
			}

			//加载APP插件
			ret = plugin->Load();
			if (ret != SUCCESS_X) {
				Error("Load plugin pluginPath:{} appName:{} failed:{}",
						plugin_path_, appName, getErrMsg(ret));
				return ret;
			}

			//检查APP插件版本号
			//if (plugin->GetVersion() != cfg_->apps[it->second].version) {
			//	Warn("plugin({}) version is inconisitent(given {} read {})",
			//			cfg_->apps[it->second].plugin, cfg_->apps[it->second].version, plugin->getVersion());
			//}

			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother
