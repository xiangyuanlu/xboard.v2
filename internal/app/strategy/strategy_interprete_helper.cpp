#include "internal/app/strategy/strategy_interprete_helper.h"
#include "internal/app/strategy/strategy_interprete_C02.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		StrategyInterpreteHelper * StrategyInterpreteHelper::g_pStrategyInterpreteHelper = new StrategyInterpreteHelper;

		int StrategyInterpreteHelper::Init(const InterpreteConf *interpreteConf) {
			//根据需要扩展更多的解释器引擎
			if (interpreteConf->name == "C02") {
				interpreter_ = std::make_shared<StrategyInterpreteC02>();
			//} else if (interpreteConf->name == "KE") {
			//	interpreter_ = std::make_shared<StrategyInterpreteKE>();
			} else {
				return PARAMS_ERROR;
			}

			return interpreter_->Init(interpreteConf->conf);
		}

	} // namespace xboard
} // namespace xbrother
