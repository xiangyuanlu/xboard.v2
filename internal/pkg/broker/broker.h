#pragma once

#include <memory>

#include "internal/pkg/queue/queue.h"

#include "internal/pkg/config/queueconf.h"

namespace xbrother {

	class IBroker {
		public:
			IBroker() {}

			virtual ~IBroker() {}

			virtual int Subscribe(const QueueConf *conf, std::shared_ptr<IQueue> &queue) = 0;

			virtual int Publish(const std::string &topicName, std::string &data) = 0;
	};

} // namespace xbrother
