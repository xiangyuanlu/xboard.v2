#pragma once

#include "agent_plugin.h"

namespace xbrother {
	namespace xboard {

		typedef IAgent *(*AGENT_CREATE_FUNC)();

		typedef std::string (*AGENT_VER_FUNC)();

		class SoAgentPlugin : public IAgentPlugin {
			public:
				SoAgentPlugin(const std::string &plugin_path, AgentConf *cfg);
				~SoAgentPlugin();

				bool Load() override;
				bool UnLoad() override;
				bool CreateAgent(std::shared_ptr<IAgent> &agent) override;
				const std::string &GetVersion() const override;

			private:
				std::string plugin_path_;				//采集代理插件路径
				AgentConf * cfg_;						//采集代理配置
				std::string so_file_;					//so文件
				void *handle_;							//so句柄
				AGENT_CREATE_FUNC func_handle_;			//采集代理创建函数
				std::string version_;					//so版本
		};

	} // namespace xboard
} // namespace xbrother
