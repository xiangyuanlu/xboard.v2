#pragma once

#include <memory>

#include "internal/pkg/config/strategyconf.h"

#include "internal/app/strategy/strategy_schedule.h"

namespace xbrother {
	namespace xboard {

		class StrategyScheduleHelper {
			public:
				StrategyScheduleHelper() {}

				~StrategyScheduleHelper() {}

				static StrategyScheduleHelper * GetInstance() { return g_pStrategyScheduleHelper; }

				//根据参数初始化策略调度器
				int Init(const ScheduleConf *scheduleConf);

				//获取策略调度器
				const std::shared_ptr<IStrategySchedule> &GetScheduler() const { return scheduler_; }

			private:
				static StrategyScheduleHelper * g_pStrategyScheduleHelper;		//helper单例
				std::shared_ptr<IStrategySchedule> scheduler_;					//策略调度器
		};

	} // namespace xboard
} // namespace xbrother

