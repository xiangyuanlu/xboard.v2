#pragma once

#include <memory>

#include "internal/app/strategy/strategy_interprete.h"

#include "internal/pkg/config/schedulesimpleconf.h"

namespace xbrother {
	namespace xboard {

		class StrategyInterpreteHelper {
			public:
				StrategyInterpreteHelper() {}

				~StrategyInterpreteHelper() {}

				static StrategyInterpreteHelper * GetInstance() { return g_pStrategyInterpreteHelper; }

				//根据参数初始化策略解释器
				int Init(const InterpreteConf *interpreteConf);

				//获取策略解释器
				const std::shared_ptr<IStrategyInterprete> &GetInterpreter() const { return interpreter_; }

			private:
				static StrategyInterpreteHelper * g_pStrategyInterpreteHelper;		//helper单例
				std::shared_ptr<IStrategyInterprete> interpreter_;					//解释器
		};

	} // namespace xboard
} // namespace xbrother

