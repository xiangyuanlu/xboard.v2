#pragma once
#include <atomic>
#include <mutex>
#include <queue>
#include <thread>
namespace xbrother {
namespace xboard {
struct CommandInfo {
  /* data */
};

//只对执行操作的命令做异步，查询命令需要同步等返回的结果
class SmartDoorCommScheduler {
 public:
  SmartDoorCommScheduler() = default;
  ~SmartDoorCommScheduler() = default;

 public:
  bool Start();
  bool Stop();
  bool PushCommand(const CommandInfo& comm);
  bool DelCommand(const CommandInfo& comm);
  bool PopCommand(CommandInfo& comm);
  size_t CommQueueSize() { return m_commQ.size(); }

 private:
  void CommandWork();
  void DoCommand(const CommandInfo& comm);

 private:
  std::atomic<bool> m_runFlag;
  std::mutex m_commMtx;
  std::thread m_commandThread;
  std::queue<CommandInfo> m_commQ;
};

}  // namespace xboard
}  // namespace xbrother
