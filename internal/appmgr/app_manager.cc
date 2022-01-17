#include "internal/appmgr/app_manager.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		AppManager::AppManager() {
			flag_ = false;
		}

		AppManager::~AppManager() {
		}

		int AppManager::Init(const std::shared_ptr<xbrother::XBoardConf> &cfg) {
			int ret = 0;
			cfg_ = cfg;

			//初始化APP插件管理器
			pluginMgr_ = std::make_shared<AppPluginManager>();
			if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
							cfg_->app_manager.apps, cfg_->app_manager.plugin_path))) {
				Error("app plugin manager init failed:{}", getErrMsg(ret));
				return PLUGIN_INIT_ERROR;
			}
			Info("app plugin mananger init success");

			auto appsConf = pluginMgr_->GetAppsConf();
			for (auto & conf : appsConf->apps) {
				//未启用的APP无需加载
				if (!conf.enable) continue;

				//创建APP
				std::shared_ptr<IApp> app;
				ret = pluginMgr_->CreateApp(conf.name, app);
				if (ret != SUCCESS_X || !app) {
					Error("CreateApp appName:{} failed:{}", conf.name, getErrMsg(ret));
					return ret;
				}
				Info("CreateApp appName:{} success", conf.name);

				//初始化APP
				ret = app->Init(this);
				if (ret != SUCCESS_X) {
					Error("Init appName:{} failed:{}", conf.name, getErrMsg(ret));
					return ret;
				}
				Info("Init appName:{} success", conf.name);

				//管理APP
				appList_.push_back(std::make_pair(conf.name, app));
				appMap_[conf.name] = app;
			}

			return SUCCESS_X;
		}

		int AppManager::Start() {
			{//启动各个APP
				int ret = 0;
				for (auto it = appList_.begin(); it != appList_.end(); it++) {
					ret = it->second->Start();
					if (ret != SUCCESS_X) {
						Error("{} app start failed:{}", it->first, getErrMsg(ret));
						return ret;
					}
				}
			}

			//AppMgr线程阻塞，待业务停止后唤醒
			std::unique_lock<std::mutex> lck(mtx_);
			while(!flag_) {
				cv_.wait(lck);
			}
			Info("AppMgr thread exit");
			return SUCCESS_X;
		}

		int AppManager::Stop() {
			int ret1 = 0;
			{//停止各个APP
				int ret2 = 0;
				for (auto it = appList_.rbegin(); it != appList_.rend(); it++) {
					ret2 = it->second->Stop();
					if (ret2 != SUCCESS_X) {
						Error("{} app stop failed:{}", it->first, getErrMsg(ret2));
						ret1 = ret2;
					}
				}
			}

			//业务停止，唤醒AppMgr线程退出
			std::unique_lock<std::mutex> lck(mtx_);
			flag_ = true;
			cv_.notify_all();
			return ret1;
		}

		AppConf * AppManager::GetAppConfByName(const std::string &appName) {
			return pluginMgr_->GetAppConf(appName);
		}

		std::shared_ptr<IApp> AppManager::GetAppByName(const std::string &appName) {
			//无需加锁
			auto it = appMap_.find(appName);
			if (it != appMap_.end()) {
				return it->second;
			}

			return nullptr;
		}

	} // namespace xboard
} // namespace xbrother
