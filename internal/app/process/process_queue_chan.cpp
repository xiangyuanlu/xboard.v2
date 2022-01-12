#include "process_queue_chan.h"

namespace xbrother {
	namespace xboard {

		ProcessQueueByChan::ProcessQueueByChan() {

		}

		ProcessQueueByChan::~ProcessQueueByChan() {

		}

		ProcessQueueByChan::ProcessQueueByChan(int capacity) : capacity_(capacity) {
#ifdef LIBGO
			chan_ = std::make_shared<co_chan<std::string>>(capacity);
#else
			chan_ = std::make_shared<std::list<std::string>>();
#endif
		}

		bool ProcessQueueByChan::Push(std::string &data) {
			bool flag = false;
#ifdef LIBGO
			flag = chan_->TryPush(data);
#else
			chanLock_.lock();
			if (chan_->size() < (size_t)capacity_) {
				chan_->emplace_back(data);
				flag = true;
			}
			chanLock_.unlock();                         
#endif
			return flag;
		}

		bool ProcessQueueByChan::Pop(std::string &data) {
			bool flag = false;
#ifdef LIBGO
			flag = chan_->TryPop(data);
#else
			chanLock_.lock();
			if (!chan_->empty()) {
				data = chan_->front();
				chan_->pop_front();
				flag = true;
			}
			chanLock_.unlock();                         
#endif
			return flag;
		}

	} // namespace xboard
} // namespace xbrother
