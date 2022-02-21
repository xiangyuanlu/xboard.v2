#pragma once

#include <string>
#include <unordered_map>
#include <shared_mutex>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
	namespace xboard {

		class StrategySpotCache {
			public:
				StrategySpotCache() {}

				~StrategySpotCache() {}

				static StrategySpotCache * GetInstance() { return g_pStrategySpotCache; }

				void Set(const SpotValue &sv);

				bool GetValue(const std::string &key, std::pair<std::string, XbrotherStatus> &value);

			private:
				static StrategySpotCache * g_pStrategySpotCache;			//单例
				std::unordered_map<std::string,
					std::pair<std::string, XbrotherStatus>> res2Value;		//测点与值映射
				std::shared_mutex res2ValueLock;							//读写锁
		};

	} // namespace xboard
} // namespace xbrother

