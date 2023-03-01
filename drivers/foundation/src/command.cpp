#include "command.h"

int Command::DO(int sts) { return 0; }
int Command::Notify(int sts) {
  {
    if (forceExec_ && (sts == CommandStatus::kStatusStop)) return 0;
    std::lock_guard<std::mutex> lock(mtxWait_);

    cmdSts_ = sts;
    if ((sts & 0xff) == 0) {
      xSts_ = XbrotherStatus::Normal;
    } else if ((sts & 0xff00) == 0x0100) {  //重试次数超限

      sts = sts & 0xff;

      switch (sts) {
        case CommandStatus::kStatusSendFail:
        case CommandStatus::kStatusNoResponse:
          xSts_ = XbrotherStatus::CommunicationError;  //无法发包，或则没回包
          break;
        case CommandStatus::kStatusResponseErr:
          xSts_ = XbrotherStatus::ErrorData;
          break;
        case CommandStatus::kStatusStop:
          xSts_ = XbrotherStatus::StopCollect;
          break;
      }
    }
  }

  condWait_.notify_one();

  return 0;
}
int Command::Wait() {
  std::unique_lock<std::mutex> lock(mtxWait_);
  cmdSts_ = -1;
  if (condWait_.wait_for(lock, std::chrono::seconds(30), [this] { return ((this->cmdSts_ >= 0) && ((this->cmdSts_ & 0xff) != CommandStatus::kStatusStop)); })) {
    return this->cmdSts_;
  }
  return -1;
}
int Command::SetPriority(int priority) {
  if (priority <= 1) return -1;
  priority_ = priority;
  return 0;
}