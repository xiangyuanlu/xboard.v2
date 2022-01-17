#pragma once

#include "internal/app/process/process_plugin.h"

#include "internal/pkg/config/processorsconf.h"

namespace xbrother {
	namespace xboard {

		class SoProcessPlugin : public IProcessPlugin {
			public:
				SoProcessPlugin();

				~SoProcessPlugin();

				SoProcessPlugin(const std::string &plugin_path, ProcessorConf *cfg);

				int Load() override;

				int UnLoad() override;

				int CreateProcessor(std::shared_ptr<Processor> &processor) override;

				const std::string GetVersion() override;

			private:
				std::string plugin_path_;				//处理器插件路径
				ProcessorConf * cfg_;					//处理器配置
				std::string so_file_;					//so文件
				void * handle_;							//so句柄
		};

	} // namespace xboard
} // namespace xbrother
