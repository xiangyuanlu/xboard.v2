#pragma once

#include "internal/pkg/config/agentsconf.h"
#include "internal/app/collect/agent_plugin.h"

namespace xbrother {
	namespace xboard {

		class SoAgentPlugin : public IAgentPlugin {
			public:
				SoAgentPlugin();

				~SoAgentPlugin();

				SoAgentPlugin(const std::string &plugin_path, AgentConf *cfg);

				int Load() override;

				int UnLoad() override;

				int CreateAgent(std::shared_ptr<Agent> &agent) override;

				const std::string GetVersion() override;

			private:
				std::string plugin_path_;				//采集代理插件路径
				AgentConf * cfg_;						//采集代理配置
				std::string so_file_;					//so文件
				void * handle_;							//so句柄
		};

	} // namespace xboard
} // namespace xbrother
