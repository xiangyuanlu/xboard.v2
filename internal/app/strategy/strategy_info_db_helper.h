#pragma once

#include <memory>

#include "internal/app/strategy/strategy_info_db.h"

#include "internal/pkg/config/strategyconf.h"

namespace xbrother {
	namespace xboard {

		class StrategyInfoDBHelper {
			public:
				StrategyInfoDBHelper() {}

				~StrategyInfoDBHelper() {}

				static StrategyInfoDBHelper * GetInstance() { return g_pStrategyInfoDBHelper; }

				//根据参数初始化策略信息数据库
				int Init(const InfoDBConf *dbConf);

				//获取策略信息数据库
				const std::shared_ptr<IStrategyInfoDB> &GetInfoDB() const { return infoDB_; }

			private:
				static StrategyInfoDBHelper * g_pStrategyInfoDBHelper;		//helper单例
				std::shared_ptr<IStrategyInfoDB> infoDB_;					//信息数据库
		};

	} // namespace xboard
} // namespace xbrother

