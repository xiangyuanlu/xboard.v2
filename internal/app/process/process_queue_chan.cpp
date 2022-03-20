#include "internal/app/process/process_queue_chan.h"

namespace xbrother {
namespace xboard {

ProcessQueueByChan::ProcessQueueByChan() {}

ProcessQueueByChan::~ProcessQueueByChan() {}

ProcessQueueByChan::ProcessQueueByChan(int capacity)
    :
#ifdef LIBGO
#ifdef PUSHDIRECT
      chan_(std::make_shared<co_chan<std::shared_ptr<SpotValueWrapper>>>(capacity)),
#else
      chan_(std::make_shared<co_chan<std::string>>(capacity)),
#endif
#else
#ifdef PUSHDIRECT
      chan_(std::make_shared<std::list<std::shared_ptr<SpotValueWrapper>>>()),
#else
      chan_(std::make_shared<std::list<std::string>>()),
#endif
#endif
      size_(0),
      capacity_(static_cast<size_t>(capacity)) {
}

#ifdef PUSHDIRECT
bool ProcessQueueByChan::Push(const std::shared_ptr<SpotValueWrapper> &data) {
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
  if (size_ < capacity_) {  //避免使用list.size()，时间复杂度O(N)
    chan_->emplace_back(data);
    ++size_;
    flag = true;
  }
  chanLock_.unlock();
#endif
  return flag;
}

bool ProcessQueueByChan::Pop(std::shared_ptr<SpotValueWrapper> &data) {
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
  if (size_ > 0) {  //避免使用list.size()，时间复杂度O(N)
    data = chan_->front();
    chan_->pop_front();
    --size_;
    flag = true;
  }
  chanLock_.unlock();
#endif
  return flag;
}

void ProcessQueueByChan::PushWait(const std::shared_ptr<SpotValueWrapper> &data) {
#ifdef LIBGO
  chan_ << data;
  chanLock_.lock();
  ++size_;
  chanLock_.unlock();
#else
  chanLock_.lock();
  while (size_ == capacity_) {
    fullCond_.wait(chanLock_);
  }
  chan_->emplace_back(data);
  ++size_;
  emptyCond_.notify_one();
  chanLock_.unlock();
#endif
}

void ProcessQueueByChan::PopWait(std::shared_ptr<SpotValueWrapper> &data) {
#ifdef LIBGO
  chan_ >> data;
  chanLock_.lock();
  --size_;
  chanLock_.unlock();
#else
  chanLock_.lock();
  while (size_ == 0) {
    emptyCond_.wait(chanLock_);
  }
  data = chan_->front();
  chan_->pop_front();
  --size_;
  fullCond_.notify_one();
  chanLock_.unlock();
#endif
}
#else
bool ProcessQueueByChan::Push(const std::string &data) {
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
  if (size_ < capacity_) {  //避免使用list.size()，时间复杂度O(N)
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
  if (size_ > 0) {  //避免使用list.size()，时间复杂度O(N)
    data = chan_->front();
    chan_->pop_front();
    --size_;
    flag = true;
  }
  chanLock_.unlock();
#endif
  return flag;
}

void ProcessQueueByChan::PushWait(const std::string &data) {
#ifdef LIBGO
  chan_ << data;
  chanLock_.lock();
  ++size_;
  chanLock_.unlock();
#else
  chanLock_.lock();
  while (size_ == capacity_) {
    fullCond_.wait(chanLock_);
  }
  chan_->emplace_back(data);
  ++size_;
  emptyCond_.notify_one();
  chanLock_.unlock();
#endif
}

void ProcessQueueByChan::PopWait(std::string &data) {
#ifdef LIBGO
  chan_ >> data;
  chanLock_.lock();
  --size_;
  chanLock_.unlock();
#else
  chanLock_.lock();
  while (size_ == 0) {
    emptyCond_.wait(chanLock_);
  }
  data = chan_->front();
  chan_->pop_front();
  --size_;
  fullCond_.notify_one();
  chanLock_.unlock();
#endif
}
#endif

bool ProcessQueueByChan::IsFull() {
  bool isFull = false;
  chanLock_.lock_shared();
  if (size_ == capacity_) {
    isFull = true;
  }
  chanLock_.unlock_shared();
  return isFull;
}

size_t ProcessQueueByChan::FreeSize() {
  size_t size = 0;
  chanLock_.lock_shared();
  size = capacity_ - size_;
  chanLock_.unlock_shared();
  return size;
}

size_t ProcessQueueByChan::Size() {
  size_t size = 0;
  chanLock_.lock_shared();
  size = size_;
  chanLock_.unlock_shared();
  return size;
}

}  // namespace xboard
}  // namespace xbrother
