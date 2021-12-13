#pragma once

#include "internal/app/app.h"
#include "internal/appmgr/appmgr.h"

#include "strategy_scheduler.h"

namespace xbrother {
	namespace xboard {

		class StrategyApp: public IApp {
			public:
				StrategyApp();

				~StrategyApp() override;

				bool Init(IAppContext * context);

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				int Control(const std::string &resource_id, const std::string &value);

			private:
				std::shared_ptr<IAppContext> context_;
				std::shared_ptr<StrategyScheduler> scheduler_;

				bool registry_api();
		};

	} //strategy
} //xbrother

