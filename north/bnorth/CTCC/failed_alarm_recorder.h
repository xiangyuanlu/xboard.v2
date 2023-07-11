// 重传告警标识
// 通信异常,不改标识;SC已收到但被拒绝,则标识+1
#pragma once
#include <mutex>
#include <string>
#include <unordered_map>

namespace xbrother {
namespace xboard {

enum class SentStatus {
  Normal = 0,    //正常
  ConnectError,  //告警发送失败
  RefusedError   //存在已发送到SC，但被拒绝的告警，只能通过人工干预后切换为其他状态
};

class FailedAlarmRecorder {
 public:
  FailedAlarmRecorder() = default;
  FailedAlarmRecorder(std::size_t failedPos)
      : m_failedPos(failedPos), m_disconnectCount(0), m_sentStatus(SentStatus::Normal) {}
  virtual ~FailedAlarmRecorder() = default;

  /*********************偏移量标识*********************/

  inline std::size_t GetFailedPos() { return m_failedPos; }

  inline void SetFailedPos(std::size_t failedPos) { m_failedPos = failedPos; }

  //失败队列弹出popSize个告警
  inline void OnFailedQueuePop(std::size_t popSize) { m_failedPos = popSize > m_failedPos ? 0 : m_failedPos - popSize; }

  //已经检查过失败队列中的alarmNum个分发的告警
  inline void OnFailedAlarmChecked(std::size_t alarmNum) { m_failedPos += alarmNum; }

  /*********************每个告警的标识*********************/

  void MarkAlarmDisconnected(const std::string& id);

  bool MarkAlarmRefused(const std::string& id);

  void MarkAlarmNoUsed(const std::string& id);

  bool AlarmReserved(const std::string& id);

  /*********************发送状态标识*********************/

  void OnSentSuccess();

  void OnSentFailed();

  void OnSentRefused();

  SentStatus GetSentStatus();

  void Reset();

 private:
  std::unordered_map<std::string, int> m_failedMap;  //失败(非通信异常)的告警ID-累积次数
  std::size_t m_failedPos;  //失败队列中的偏移量,表示该客户端需要开始重传告警信息的位置,上限为队列大小
  std::mutex m_failedMtx;
  int m_disconnectCount;  //通信异常次数
  SentStatus m_sentStatus;  //告警发送状态。如果为RefusedError，则只能通过人工干预后切换为其他状态
};
}  // namespace xboard
}  // namespace xbrother