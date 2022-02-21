#include "internal/app/strategy/strategy_spot_cache.h"

namespace xbrother {
	namespace xboard {

		StrategySpotCache * StrategySpotCache::g_pStrategySpotCache = new StrategySpotCache;

		void StrategySpotCache::Set(const SpotValue &sv) {
			res2ValueLock.lock();
			auto it = res2Value.find(sv.resource_id);
			if (it == res2Value.end()) {
				res2Value.emplace(sv.resource_id,
						std::pair<std::string, XbrotherStatus>(sv.value, sv.status));
			} else {
				it->second.first = sv.value;
				it->second.second = sv.status;
			}
			res2ValueLock.unlock();

		}

		bool StrategySpotCache::GetValue(const std::string &key, std::pair<std::string, XbrotherStatus> &value) {
			std::shared_lock<std::shared_mutex> lock(res2ValueLock);
			auto it = res2Value.find(key);
			if (it != res2Value.end()) {
				value.first = it->second.first;
				value.second = it->second.second;
				return true;
			} else {
				return false;
			}
		}

	} // namespace xboard
} // namespace xbrother

