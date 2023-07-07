#include "CTCC_client_center.h"

#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

bool CTCCClientCenter::AddClient(const std::string& id, const nlohmann::json& cfg) {
  auto client = std::make_shared<CTCCClient>(m_clientConf, m_fileDir + id + "/", m_failedAlarmQueue.size());
  if (m_id2client.empty()) m_vipID = id;
  client->InitMessageProxy();
  if (!client->UpdateOption(cfg)) return false;
  if (!m_id2client.emplace(id, client).second) return false;
  return true;
}

void CTCCClientCenter::Clear() {
  //清理失败队列
  {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    m_failedAlarmQueue.clear();
  }
  //父类清理函数
  BClientMgr<CTCCClient>::Clear();
}

void CTCCClientCenter::DispatchAlarm(const TAlarmInfo& alarmInfo) {
  bool reSend = false;
  for (auto clientIt : m_id2client) {
    if (!clientIt.second->UploadAlarm(alarmInfo)) reSend = true;
  }
  if (reSend) {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    m_failedAlarmQueue.push_front(alarmInfo);
    m_noEmptyVar.notify_all();
  }
}

void CTCCClientCenter::StartReportAlarm() {
  if (m_runReport) return;
  std::thread th(&CTCCClientCenter::ProcessFailedAlarms, this);
  m_reportThread.swap(th);
  Info("bnorth: CTCCClientCenter StartReportAlarm success");
}

void CTCCClientCenter::StopReportAlarm() {
  m_runReport = false;
  m_noEmptyVar.notify_all();
  m_runReportVar.notify_all();
  if (m_reportThread.joinable()) m_reportThread.join();
  Info("bnorth: CTCCClientCenter StopReportAlarm success");
}

void CTCCClientCenter::ProcessFailedAlarms() {
  pthread_setname_np(pthread_self(), "re_alarm_th");
  Info("bnorth: processing failed alarms...");
  while (m_runReport) {
    {
      std::unique_lock<std::mutex> lock(m_queueMtx);
      //队列为空就一直挂起
      if (m_failedAlarmQueue.empty()) {
        m_noEmptyVar.wait(lock);
        if (!m_runReport) break;
      }
    }
    DispatchFailedAlarms();
    CheckFailedAlarms();
    if (!m_runReport) break;
    //等待30s进行下一轮
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runReportVar.wait_for(lock, std::chrono::seconds(30));
  }
  Info("bnorth: failed alarms process thread exit");
}

//分发需要重传的告警
void CTCCClientCenter::DispatchFailedAlarms() {
  if (m_failedAlarmQueue.empty()) return;
  auto queueSize = m_failedAlarmQueue.size();
  for (auto clientIt : m_id2client) {
    auto beginPos = clientIt.second->GetFailedPos();
    //没有需要重传的告警
    if (beginPos >= queueSize) continue;

    std::vector<TAlarmInfo*> alarmInfos;
    GetFailedAlarms(alarmInfos, beginPos);
    clientIt.second->ReUploadAlarm(alarmInfos);
  }
}

void CTCCClientCenter::GetFailedAlarms(std::vector<TAlarmInfo*>& alarmInfos, std::size_t beginPos) {
  //   std::deque<std::string> myQueue = {"aaa", "bbb", "ccc", "ddd", "eee", "fff"};
  //   int begPos = 2;
  //   for (auto it = myQueue.rbegin() + begPos - 1; it != myQueue.rend(); it++) {
  //     std::string* ptr = &(*it);
  //     cout << *ptr << endl;
  //   }
  //   result:eee ddd ccc bbb aaa
  int num = 0;
  for (auto alarmIt = m_failedAlarmQueue.rbegin() + beginPos; alarmIt != m_failedAlarmQueue.rend() && num < 50;
       alarmIt++) {
    num++;
    alarmInfos.push_back(&(*alarmIt));
  }
}

//检查每个客户端的失败队列标识信息并更新失败队列
//通过此方式更新队列不会添加新的告警,只会减少或重新排序
void CTCCClientCenter::CheckFailedAlarms() {
  //检查所有客户端的failedPos,取一个最小值minFailed,弹出minFailed个数的告警

  // 1-获取弹出告警数量
  std::size_t popSize = 10000;
  for (auto& clientIt : m_id2client) {
    if (clientIt.second->GetFailedPos() < popSize) popSize = clientIt.second->GetFailedPos();
  }

  auto queueSize = m_failedAlarmQueue.size();
  if (popSize > queueSize) {
    Error("bnorth: client min failed events pos out of range: {}/{}, reset to queue size {}", popSize, queueSize,
          queueSize);
    popSize = queueSize;
  }
  if (popSize <= 0) return;
  // 2-检查并弹出告警
  for (auto& clientIt : m_id2client) {
    clientIt.second->OnFailedQueuePop(popSize);
  }
  for (std::size_t i = 0; i < popSize; ++i) {
    auto& alarmInfo = m_failedAlarmQueue.back();
    //检查是否还有客户端在使用,有则重新添加到队头
    bool reservedFlag = false;
    for (auto& clientIt : m_id2client) {
      if (clientIt.second->AlarmReserved(alarmInfo.SerialNo)) {
        reservedFlag = true;
        break;
      }
    }
    if (reservedFlag) m_failedAlarmQueue.push_front(alarmInfo);
    m_failedAlarmQueue.pop_back();
  }
}

}  // namespace xboard
}  // namespace xbrother