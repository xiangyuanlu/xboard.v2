#pragma once

#include <memory>

#include "internal/pkg/queue/queue.h"

#include "third_party/libgo/libgo/coroutine.h"

namespace xbrother {
	namespace xboard {

		class ProcessQueueByChan : public IQueue {
			public:
				ProcessQueueByChan();

				~ProcessQueueByChan();

				ProcessQueueByChan(int capacity);

				bool Push(std::string &data) override;

				bool Pop(std::string &data) override;

			private:
				std::shared_ptr<co_chan<std::string>> chan_;
		};

	} // namespace xboard
} // namespace xbrother
