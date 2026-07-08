#include <queue>

#include "internal/appmgr/app_manager.h"

#include "internal/pkg/role/role_manager.h"
#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"
#include "pkg/util/strings/x_split.h"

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
			xbrother::RoleManager::Instance().Init(cfg_->ha);

			//初始化APP插件管理器
			pluginMgr_ = std::make_shared<AppPluginManager>();
			if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
							cfg_->app_manager.apps, cfg_->app_manager.plugin_path))) {
				Error("app plugin manager init failed:{}", getErrMsg(ret));
				return PLUGIN_INIT_ERROR;
			}

			//拓扑排序&&判断是否有环
			std::vector<std::string> appsSorted;
			bool hasNoCircle = topoSort(appsSorted);
			if (!hasNoCircle) {
				Error("app DAG has circle, please check deps of apps.json");
				return GRAPH_CIRCLE_ERROR;
			}

			//按顺序创建并初始化APP
			Info("app manager initing");
			for (auto & appName : appsSorted) {
				//创建APP
				std::shared_ptr<IApp> app;
				ret = pluginMgr_->CreateApp(appName, app);
				if (ret != SUCCESS_X || !app) {
					Error("CreateApp appName:{} failed:{}", appName, getErrMsg(ret));
					return ret;
				}
				Info("CreateApp appName:{} success", appName);

				//初始化APP
				ret = app->Init(this);
				if (ret != SUCCESS_X) {
					Error("Init appName:{} failed:{}", appName, getErrMsg(ret));
					return ret;
				}
				Info("Init appName:{} success", appName);

				//管理APP
				appList_.push_back(std::make_pair(appName, app));
				appMap_[appName] = app;
			}
			Info("app manager inited");

			return SUCCESS_X;
		}

		int AppManager::Start() {
			Info("app manager starting");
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
			Info("app manager started");

			//AppMgr线程阻塞，待业务停止后唤醒
			std::unique_lock<std::mutex> lck(mtx_);
			while(!flag_) {
				// 对flag_进行了校验，避免了伪唤醒
				cv_.wait(lck); // NOSONAR
			}
			return SUCCESS_X;
		}

		int AppManager::Stop() {
			xbrother::RoleManager::Instance().StopMonitor();
			Info("app manager stopping");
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
			Info("app manager stopped");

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

		bool AppManager::topoSort(std::vector<std::string> &appsSorted) {
			size_t degree, appEnableSum = 0;
			std::unordered_map<std::string, bool> appEnabled;
			std::unordered_map<std::string, size_t> appInDegree;
			std::multimap<std::string, std::string> appEdge;
			std::queue<std::string> zeroDegree;

			auto appsConf = pluginMgr_->GetAppsConf();
			for (auto & conf : appsConf->apps) {
				//未启用的APP无需加载
				if (conf.enable) {
					appEnabled[conf.name] = true;
					appEnableSum++;
				}

				//更新入度、边及零入度节点
				std::vector<std::string> apps;
				util::SplitString(conf.deps, ",", apps);
				degree = apps.size();
				appInDegree[conf.name] = degree;
				if (degree == 0) zeroDegree.push(conf.name);
				for (auto & app : apps) {
					appEdge.insert(std::make_pair(app, conf.name));
				}
			}

			std::string appPoped;
			while (!zeroDegree.empty()) {
				//零入度出队列
				appPoped = zeroDegree.front();
				zeroDegree.pop();
				if (appEnabled[appPoped]) {
					appsSorted.push_back(appPoped);
				}

				//查找相邻边
				auto pr = appEdge.equal_range(appPoped);
				if (pr.first == appEdge.end()) continue;

				//相邻边入度减1，零入度进队列
				for (auto it = pr.first; it != pr.second; it++) {
					auto it2 = appInDegree.find(it->second);
					if (it2 == appInDegree.end()) continue;
					if (--it2->second == 0) {
						zeroDegree.push(it->second);
					}
				}
			}

			//判断是否有环
			if (appsSorted.size() == appEnableSum)
				return true;
			return false;
		}

	} // namespace xboard
} // namespace xbrother
