#pragma once

#include "internal/appmgr/app_plugin.h"

#include "internal/pkg/config/appsconf.h"

namespace xbrother {
	namespace xboard {

		typedef IApp *(*CREATEAPP_FUNC)();

		class SoAppPlugin : public IAppPlugin {
			public:
				SoAppPlugin();

				~SoAppPlugin();

				SoAppPlugin(const std::string &plugin_path, AppConf *cfg);

				int Load() override;

				int UnLoad() override;

				int CreateApp(std::shared_ptr<IApp> &app) override;

				const std::string GetVersion() override;

			private:
				std::string plugin_path_;		//APP插件路径
				AppConf * cfg_;					//APP配置
				std::string so_file_;			//so文件
				void * handle_;					//so句柄
		};

	} // namespace xboard
} // namespace xbrother
