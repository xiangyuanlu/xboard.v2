#include "internal/app/strategy/strategy_schedule_helper.h"
#include "internal/app/strategy/strategy_schedule_simple.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		StrategyScheduleHelper * StrategyScheduleHelper::g_pStrategyScheduleHelper = new StrategyScheduleHelper;

		int StrategyScheduleHelper::Init(const ScheduleConf *scheduleConf) {
			//根据需要扩展更多的调度引擎
			if (scheduleConf->name == "simple") {
				scheduler_ = std::make_shared<StrategyScheduleSimple>();
			//} else if (scheduleConf->name == "advance") {
			//	scheduler_ = std::make_shared<StrategyScheduleAdvance>();
			} else {
				return PARAMS_ERROR;
			}

			return scheduler_->Init(scheduleConf->conf);
		}

	} // namespace xboard
} // namespace xbrother
