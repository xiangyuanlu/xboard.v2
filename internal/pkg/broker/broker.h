#pragma once

#include <memory>

#include "internal/pkg/queue/queue.h"

class IBroker {
	public:
		IBroker() {};

		virtual ~IBroker() {};

		virtual int Subscribe(const std::string &queueName, std::shared_ptr<IQueue> &queue) = 0;

		virtual int Publish(const std::string &queueName, std::string &data) = 0;
};
