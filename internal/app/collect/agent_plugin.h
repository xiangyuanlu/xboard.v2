#pragma once

#include <memory>

#include "internal/pkg/config/agentsconf.h"

#include "internal/app/collect/agent_impl.h"

namespace xbrother {
	namespace xboard {

		class IAgentPlugin {
			public:
				IAgentPlugin() {}

				virtual ~IAgentPlugin() {}

				virtual int Load() = 0;

				virtual int UnLoad() = 0;

				virtual int CreateAgent(std::shared_ptr<Agent> &agent) = 0;

				virtual const std::string GetVersion() = 0;
		};

	} // namespace xboard
} // namespace xbrother
