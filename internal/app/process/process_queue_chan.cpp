#include "process_queue_chan.h"

namespace xbrother {
	namespace xboard {

		ProcessQueueByChan::ProcessQueueByChan() {

		}

		ProcessQueueByChan::~ProcessQueueByChan() {

		}

		ProcessQueueByChan::ProcessQueueByChan(int capacity) {
			chan_ = std::make_shared<co_chan<std::string>>(capacity);
		}

		bool ProcessQueueByChan::Push(std::string &data) {
			return chan_->TryPush(data);
		}

		bool ProcessQueueByChan::Pop(std::string &data) {
			return chan_->TryPop(data);
		}

	} // namespace xboard
} // namespace xbrother
