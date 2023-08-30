#include "command_scheduler.h"
namespace xbrother {
namespace xboard {
bool SmartDoorCommScheduler::Start() {
  if (m_runFlag) Stop();
  std::thread th(&SmartDoorCommScheduler::CommandWork, this);
  pthread_setname_np(th.native_handle(), "CommandWork");
  m_commandThread.swap(th);
  return true;
}
bool SmartDoorCommScheduler::Stop() {
  m_runFlag = false;

  if (m_commandThread.joinable()) m_commandThread.join();
  return true;
}

bool SmartDoorCommScheduler::PushCommand(const CommandInfo& comm) {
  std::unique_lock<std::mutex> lock(m_commMtx);
  m_commQ.push(comm);
  return true;
}
bool SmartDoorCommScheduler::DelCommand(const CommandInfo& comm) { return true; }
bool SmartDoorCommScheduler::PopCommand(CommandInfo& comm) {
  std::unique_lock<std::mutex> lock(m_commMtx);
  if (m_commQ.empty()) return false;
  comm = m_commQ.front();
  m_commQ.pop();
}
void SmartDoorCommScheduler::CommandWork() {
  while (m_runFlag) {
    if (CommQueueSize() > 0) {
      CommandInfo comm;
      PopCommand(comm);
      DoCommand(comm);
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(10000));
    }
  }
}

void SmartDoorCommScheduler::DoCommand(const CommandInfo& comm) {}

}  // namespace xboard
}  // namespace xbrother