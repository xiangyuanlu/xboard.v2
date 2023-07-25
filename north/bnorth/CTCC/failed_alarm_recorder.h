// 重传告警标识
// 通信异常,不改标识;SC已收到但被拒绝,则标识+1
#pragma once
#include <mutex>
#include <string>
#include <unordered_map>

namespace xbrother {
namespace xboard {

class FailedAlarmRecorder {
 public:
  FailedAlarmRecorder() = default;
  FailedAlarmRecorder(std::size_t failedPos) : m_failedPos(failedPos) {}
  virtual ~FailedAlarmRecorder() = default;

  inline std::size_t GetFailedPos() { return m_failedPos; }

  inline void SetFailedPos(std::size_t failedPos) { m_failedPos = failedPos; }

  //失败队列弹出popSize个告警
  inline void OnFailedQueuePop(std::size_t popSize) { m_failedPos = popSize > m_failedPos ? 0 : m_failedPos - popSize; }

  //已经检查过失败队列中的alarmNum个分发的告警
  inline void OnFailedAlarmChecked(std::size_t alarmNum) { m_failedPos += alarmNum; }

  void MarkAlarmDisconnected(const std::string& id);

  bool MarkAlarmRefused(const std::string& id);

  void MarkAlarmNoUsed(const std::string& id);

  bool AlarmReserved(const std::string& id);

 protected:
  std::unordered_map<std::string, int> m_failedMap;  //失败(非通信异常)的告警ID-累积次数
  std::size_t m_failedPos;  //失败队列中的偏移量,表示该客户端需要开始重传告警信息的位置,上限为队列大小
  std::mutex m_failedMtx;
};
}  // namespace xboard
}  // namespace xbrother