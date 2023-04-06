#pragma once

#include <string>
#include <unordered_map>
#include <shared_mutex>

#include "pkg/boarddef/spot_value.h"
#include "pkg/shared_resource/shr_center.h"

namespace xbrother {
	namespace xboard {

		class StrategySpotCache: public resource::IResourceSubscriber {
			public:
				StrategySpotCache() {}

				~StrategySpotCache() {}

				static std::shared_ptr<StrategySpotCache>& GetInstance() { return g_pStrategySpotCache; }

				void Set(const SpotValue &sv);

				bool GetValue(const std::string &key, std::pair<std::string, XbrotherStatus> &value);

			protected:
				void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) final;
				void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) final;
				void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) final;

			private:
				static std::shared_ptr<StrategySpotCache> g_pStrategySpotCache;			//单例
				std::unordered_map<std::string,
					std::pair<std::string, XbrotherStatus>> res2Value;		//测点与值映射
				std::shared_mutex res2ValueLock;							//读写锁
		};

	} // namespace xboard
} // namespace xbrother

