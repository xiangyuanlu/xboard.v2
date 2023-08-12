#include "failed_alarm_recorder.h"

namespace xbrother {
namespace xboard {

void FailedAlarmRecorder::MarkAlarmDisconnected(const std::string& id) {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  if (m_failedMap.find(id) == m_failedMap.end()) {
    m_failedMap[id] = 0;
  }
}

bool FailedAlarmRecorder::MarkAlarmRefused(const std::string& id) {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  auto& failedCount = m_failedMap[id];
  //发送次数的标识最多重复发送三次
  if (failedCount > 3) {
    m_failedMap.erase(id);
    return false;
  }
  failedCount++;
  return true;
}

void FailedAlarmRecorder::MarkAlarmNoUsed(const std::string& id) {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  m_failedMap.erase(id);
}

bool FailedAlarmRecorder::AlarmReserved(const std::string& id) {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  return m_failedMap.find(id) != m_failedMap.end();
}

void FailedAlarmRecorder::OnSentSuccess() {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  m_disconnectCount = 0;
  if (m_sentStatus != SentStatus::RefusedError) m_sentStatus = SentStatus::Normal;
}

void FailedAlarmRecorder::OnSentFailed() {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  m_disconnectCount++;
  if (m_sentStatus != SentStatus::RefusedError && m_disconnectCount >= 3) m_sentStatus = SentStatus::ConnectError;
}

void FailedAlarmRecorder::OnSentRefused() {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  m_sentStatus = SentStatus::RefusedError;
}

SentStatus FailedAlarmRecorder::GetSentStatus() {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  return m_sentStatus;
}

void FailedAlarmRecorder::Reset() {
  std::lock_guard<std::mutex> locker(m_failedMtx);
  m_failedMap.clear();
  m_failedPos = 0;
  m_disconnectCount = 0;
  m_sentStatus = SentStatus::Normal;
}

}  // namespace xboard
}  // namespace xbrother