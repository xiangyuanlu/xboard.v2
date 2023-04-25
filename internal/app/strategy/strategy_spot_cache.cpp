#include "internal/app/strategy/strategy_spot_cache.h"

namespace xbrother {
	namespace xboard {
		std::shared_ptr<StrategySpotCache> StrategySpotCache::g_pStrategySpotCache = std::make_shared<StrategySpotCache>();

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

		void StrategySpotCache::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
			for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
				std::string rid = resource_ids->resource_id(i)+"_";
				//设备RID_XXX 一定是测点RID
				int matchLen = rid.size();
				res2ValueLock.lock();
				for(auto it = res2Value.begin(); it != res2Value.end();){
					if(it->first.substr(0, matchLen) == rid){
						it = res2Value.erase(it);
					}else{
						++it;
					}
				}
				res2ValueLock.unlock();
			}
		}

		void StrategySpotCache::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources){;}
		void StrategySpotCache::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs){;}

	} // namespace xboard
} // namespace xbrother

