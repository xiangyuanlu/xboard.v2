#pragma once

#include "internal/app/north/north_plugin.h"

#include "internal/pkg/config/northsconf.h"

namespace xbrother {
	namespace xboard {

		class SoNorthPlugin : public INorthPlugin {
			public:
				SoNorthPlugin();

				~SoNorthPlugin();

				SoNorthPlugin(const std::string &plugin_path, NorthorConf *cfg);

				int Load() override;

				int UnLoad() override;

				int CreateNorth(std::shared_ptr<Northor> &northor) override;

				const std::string GetVersion() override;

			private:
				std::string plugin_path_;				//北向代理插件路径
				NorthorConf * cfg_;						//北向代理配置
				std::string so_file_;					//so文件
				void * handle_;							//so句柄
		};

	} // namespace xboard
} // namespace xbrother
