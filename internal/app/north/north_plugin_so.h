#pragma once

#include "internal/app/north/north_plugin.h"

#include "internal/pkg/config/northsconf.h"

namespace xbrother {
	namespace xboard {

		class SoNorthPlugin : public INorthPlugin {
			public:
				SoNorthPlugin();

				~SoNorthPlugin();

				SoNorthPlugin(const std::string &plugin_path, NorthConf *cfg);

				int Load() override;

				int UnLoad() override;

				int CreateNorth(std::shared_ptr<North> &north) override;

				const std::string GetVersion() override;

			private:
				std::string plugin_path_;				//北向代理插件路径
				NorthConf * cfg_;						//北向代理配置
				std::string so_file_;					//so文件
				void * handle_;							//so句柄
		};

	} // namespace xboard
} // namespace xbrother
