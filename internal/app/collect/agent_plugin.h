#pragma once

#include <string>
#include <memory>

#include "internal/pkg/config/agentsconf.h"

namespace xbrother {
	namespace xboard {

		class IAgentPlugin {
			public:
				IAgentPlugin(const std::string &plugin_path, AgentConf *cfg) {};

				virtual ~IAgentPlugin() {};

				virtual bool Load() = 0;

				virtual bool UnLoad() = 0;

				virtual bool CreateAgent(std::shared_ptr<IAgent> &agent) = 0;

				virtual const std::string &GetVersion() const = 0;
		};

	} // namespace xboard
} // namespace xbrother
