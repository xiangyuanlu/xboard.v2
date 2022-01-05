#include "chan_process_queue.h"

namespace xbrother {
	namespace xboard {

		ProcessQueueByChan::ProcessQueueByChan(int capacity) {
			chan_ = std::make_shared<co_chan<std::string>>(capacity);
		}

		ProcessQueueByChan::~ProcessQueueByChan() {

		}

		bool ProcessQueueByChan::Push(std::string &data) {
			return chan_->TryPush(data);
		}

		bool ProcessQueueByChan::Pop(std::string &data) {
			return chan_->TryPop(data);
		}

	} // namespace xboard
} // namespace xbrother
