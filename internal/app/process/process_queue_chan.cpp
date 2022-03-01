#include "internal/app/process/process_queue_chan.h"

namespace xbrother {
	namespace xboard {

		ProcessQueueByChan::ProcessQueueByChan() {
		}

		ProcessQueueByChan::~ProcessQueueByChan() {
		}

		ProcessQueueByChan::ProcessQueueByChan(int capacity) :
#ifdef LIBGO
			chan_(std::make_shared<co_chan<std::string>>(capacity)),
#else
			chan_(std::make_shared<std::list<std::string>>()),
#endif
			size_(0),
			capacity_(static_cast<size_t>(capacity)) {
			}

		bool ProcessQueueByChan::Push(std::string &data) {
			bool flag = false;
#ifdef LIBGO
			flag = chan_->TryPush(data);
			if (flag) {
				chanLock_.lock();
				++size_;
				chanLock_.unlock();
			}
#else
			chanLock_.lock();
			if (size_ < capacity_) {//避免使用list.size()，时间复杂度O(N)
				chan_->emplace_back(data);
				++size_;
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
			if (flag) {
				chanLock_.lock();
				--size_;
				chanLock_.unlock();
			}
#else
			chanLock_.lock();
			if (size_ > 0) {//避免使用list.size()，时间复杂度O(N)
				data = chan_->front();
				chan_->pop_front();
				--size_;
				flag = true;
			}
			chanLock_.unlock();
#endif
			return flag;
		}

		bool ProcessQueueByChan::IsFull() {
			bool isFull = false;
			chanLock_.lock_shared();
			if (size_ == capacity_) {
				isFull = true;
			}
			chanLock_.unlock_shared();
			return isFull;
		}

	} // namespace xboard
} // namespace xbrother
