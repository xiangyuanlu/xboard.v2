#pragma once

#include "internal/pkg/proto/strategy/strategy.pb.h"

using internal::pkg::proto::strategy::StrategyRecord;
using internal::pkg::proto::strategy::StrategyNames;

namespace xbrother {
	namespace xboard {

		typedef std::function<int(const std::string &, const std::string &)> ActionCallBack;

		class IStrategyInterprete {
			public:
				IStrategyInterprete() {}

				virtual ~IStrategyInterprete() {}

				virtual int Init(const std::string &conf) = 0;

				//更新解释器某个策略
				virtual int UpdateStrategy(const StrategyRecord* request) = 0;

				//批量删除策略
				virtual int DelStrategy(const StrategyNames* request) = 0;

				//运行某个策略
				virtual int RunStrategy(const std::string &name, int hms, const ActionCallBack &cb) = 0;

				//获取测点指定范围满足触发条件的策略
				virtual int GetStrategyTriggerdBySpot(const std::vector<std::string> &resources, std::vector<std::string> &strategyNames) = 0;

				//获取当前时间满足触发条件的策略
				virtual int GetStrategyTriggerdByTime(time_t curTime, std::vector<std::string> &strategyNames) = 0;
		};

	} // namespace xboard
} // namespace xbrother
