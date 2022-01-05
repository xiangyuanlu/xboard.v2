#pragma once

#include <string>

#include "internal/pkg/queue/queue.h"

namespace xbrother {
	namespace xboard {

		class ProcessQueueByChan : public IQueue {
			public:
				ProcessQueueByChan(int capacity);

				~ProcessQueueByChan();

				bool Push(std::string &data) override;

				bool Pop(std::string &data) override;

			private:
				std::shared_ptr<co_chan<std::string>> chan_;
		};

	} // namespace xboard
} // namespace xbrother
