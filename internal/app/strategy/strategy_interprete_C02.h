#pragma once

#include <shared_mutex>

#include "internal/app/strategy/strategy_interprete.h"

namespace xbrother {
	namespace xboard {

		class StrategyInfoC02;

		class StrategyInterpreteC02 : public IStrategyInterprete {
			public:
				StrategyInterpreteC02();

				~StrategyInterpreteC02() override;

				int Init(const std::string &conf) override;

				int UpdateStrategy(const StrategyRecord* request) override;

				int DelStrategy(const StrategyNames* request) override;

				int RunStrategy(const std::string &name, int hms, const ActionCallBack &cb) override;

				int GetStrategyTriggerdBySpot(const std::vector<std::string> &resources, std::vector<std::string> &strategyNames) override;

				int GetStrategyTriggerdByTime(time_t curTime, std::vector<std::string> &strategyNames) override;

			private:
				//name2Info_增删改查
				void setName2Info(const std::string &name, const std::shared_ptr<StrategyInfoC02> &info);
				void delName2Info(const std::string &name, std::shared_ptr<StrategyInfoC02> &info);
				void getName2Info(const std::string &name, std::shared_ptr<StrategyInfoC02> &info);

				//res2Name_增删改查
				void setRes2Name(const std::vector<std::string> &resIDs, const std::string &name);
				void delRes2Name(const std::vector<std::string> &resIDs, const std::string &name);
				void getRes2Name(const std::vector<std::string> &resIDs, std::unordered_map<std::string, bool> &uniqNames);

			private:
				std::unordered_map<std::string,
					std::shared_ptr<StrategyInfoC02>> name2Info_;		//策略名与策略信息映射
				std::unordered_map<std::string,
					std::unordered_map<std::string, bool>> res2Name_;	//测点名与策略名映射
				std::shared_mutex name2InfoLock_, res2NameLock_;		//读写锁
		};

	} // namespace xboard
} // namespace xbrother

