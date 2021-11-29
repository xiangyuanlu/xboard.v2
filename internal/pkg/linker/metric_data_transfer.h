//
// Created by zhangyongchang on 2020/2/26.
//

#ifndef XBOARD_METRIC_DATA_TRANSFER_H
#define XBOARD_METRIC_DATA_TRANSFER_H

#include <string>
#include <unordered_map>

#include "lib/types/publisher.h"

namespace xbrother {
	namespace xboard {
		class MetricDataTransfer : public xbrother::publisher::IPublisher {
			public:
				MetricDataTransfer();

				~MetricDataTransfer() override;

				int RegistryDataSubscriber(const std::string &app_name, const std::shared_ptr<publisher::IPublisher> &pub);

				int UnregisterDataSubscriber(const std::string &app_name);

				bool PublishData(const xbrother::publisher::IBoardInfo *board,
						const std::vector<std::shared_ptr<publisher::ISpotInfo>> &spots) override;

			private:
				std::unordered_map<std::string, std::shared_ptr<publisher::IPublisher>> subscriber_;
		};
	} //xboard
} //xbrother

#endif //XBOARD_METRIC_DATA_TRANSFER_H
