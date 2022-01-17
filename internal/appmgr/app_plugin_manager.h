#pragma once

#include "internal/appmgr/app_plugin.h"

#include "internal/pkg/config/appsconf.h"

#include <mutex>

namespace xbrother {
	namespace xboard {

		class AppPluginManager {
			public:
				AppPluginManager();

				~AppPluginManager();

				//初始化APP插件管理器
				//--appsConfFile APP基础配置（名称、插件文件等）
				//--pluginPath APP插件目录
				int Init(const std::string &appsConfFile, const std::string &pluginPath);

				//根据APP名创建APP
				//--appName APP名称
				//--app 返回的APP
				int CreateApp(const std::string &appName, std::shared_ptr<IApp> &app);

				//根据APP名找到对应的APP配置
				//--appName APP名称
				AppConf * GetAppConf(const std::string &appName);

				//返回所有的APP配置
				std::shared_ptr<AppsConf> GetAppsConf();

			private:
				std::shared_ptr<AppsConf> cfg_;												//APP配置
				std::unordered_map<std::string, int> appToAppConfIndex;						//APP名与APP配置索引映射
				std::string plugin_path_;													//插件路径
				std::unordered_map<std::string, std::shared_ptr<IAppPlugin>> appToPlugin_;	//APP名与插件映射
				std::mutex appToPluginLock_;												//上面映射互斥锁

				//根据APP配置初始化并加载APP插件
				int initPlugin(const std::string &appName, std::shared_ptr<IAppPlugin> &plugin);
		};

	} // namespace xboard
} // namespace xbrother
