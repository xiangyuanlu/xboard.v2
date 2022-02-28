#include "command.h"

int Command::Notify(int sts) {
  {
    std::lock_guard<std::mutex> lock(mtxWait_);

    cmdSts_ = sts;
  }

  condWait_.notify_one();

  return 0;
}
int Command::Wait() {
  std::unique_lock<std::mutex> lock(mtxWait_);

  if (condWait_.wait_for(lock, std::chrono::seconds(30), [this] { return this->cmdSts_ >= 0; })) {
    return this->cmdSts_;
  }
  return -1;
}