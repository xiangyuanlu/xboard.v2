#pragma once

#include <list>
#include <mutex>
#include <utility>
#include <condition_variable>

#include "internal/appmgr/app_plugin_manager.h"

#include "internal/appcontext.h"
#include "internal/pkg/config/xboardconf.h"

namespace xbrother {
	namespace xboard {

		class AppManager : public IAppContext {
			public:
				AppManager();
				~AppManager();

				//初始化各个App
				int Init(const std::shared_ptr<XBoardConf> &cfg);

				//启动各个App
				int Start();

				//停止各个App
				int Stop();

			public:
				//获取APP服务配置
				AppConf * GetAppConfByName(const std::string &appName);

				//根据应用名获取应用
				std::shared_ptr<IApp> GetAppByName(const std::string &appName);

                // 获取日志路径
                std::string GetLogPath() { return cfg_->logger.dir; }

                // 获取HA配置
                const HAConf& GetHAConf() const { return cfg_->ha; }

            private:
                //根据APP依赖输出APP启动顺序
                bool topoSort(std::vector<std::string> &appsSorted);

			private:
				std::shared_ptr<XBoardConf> cfg_;										//服务配置
				std::shared_ptr<AppPluginManager> pluginMgr_;							//APP插件管理器
				std::list<std::pair<std::string, std::shared_ptr<IApp>>> appList_;		//APP列表
				std::unordered_map<std::string, std::shared_ptr<IApp>> appMap_;			//APP映射
				std::mutex mtx_;														//互斥锁
				std::condition_variable cv_;											//条件变量
				bool flag_;																//标志位
		};

	} // namespace xboard
} // namespace xbrother

