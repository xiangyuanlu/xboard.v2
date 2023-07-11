#include "CTCC_client_center.h"

#include "pkg/util/log/log.h"
#include "webservice/soap_util.h"

namespace xbrother {
namespace xboard {

bool CTCCClientCenter::AddClient(const std::string& id, const nlohmann::json& cfg) {
  auto client = std::make_shared<CTCCClient>(m_clientConf, m_fileDir + id + "/", GetQueueSize());
  if (m_id2client.empty()) m_vipID = id;
  client->InitMessageProxy();
  if (!client->UpdateOption(cfg)) return false;
  if (!m_id2client.emplace(id, client).second) return false;
  client->SetReconnectCallback(std::bind(&CTCCClientCenter::OnClientReconnect, this));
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

//客户端重新连接时通知立即推送一次告警
void CTCCClientCenter::OnClientReconnect() { m_runReportVar.notify_all(); }

void CTCCClientCenter::DispatchAlarm(std::shared_ptr<TAlarmInfo>& alarmInfo) {
  bool reSend = false;
  for (auto clientIt : m_id2client) {
    if (!clientIt.second->UploadAlarm(alarmInfo)) reSend = true;
  }
  if (reSend && m_runReport) AddNewAlarm(alarmInfo);
}

SentStatus CTCCClientCenter::GetClientsSentStatus() {
  SentStatus resStatus = SentStatus::Normal;
  for (auto clientIt : m_id2client) {
    auto sentStatus = clientIt.second->GetSentStatus();
    if (sentStatus > resStatus) resStatus = sentStatus;
  }
  return resStatus;
}

void CTCCClientCenter::StartReportAlarm() {
  if (m_runReport) return;
  if (!m_alarmConf) {
    Error("bnorth: alarm config is null! ignore failed alarm");
    return;
  }
  std::thread th(&CTCCClientCenter::ProcessFailedAlarms, this);
  m_reportThread.swap(th);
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
  m_runReport = true;
  while (m_runReport) {
    {
      std::unique_lock<std::mutex> lock(m_queueMtx);
      //队列为空就一直挂起
      if (m_failedAlarmQueue.empty()) {
        m_noEmptyVar.wait(lock);
        if (!m_runReport) break;
      }
    }
    CheckExpiredAlarms();
    DispatchFailedAlarms();
    CheckFailedAlarms();
    if (!m_runReport) break;
    //等待进行下一轮
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runReportVar.wait_for(lock, std::chrono::seconds(m_alarmConf->reUploadSecond));
  }
  Info("bnorth: failed alarms process thread exit");
}

//分发需要重传的告警
void CTCCClientCenter::DispatchFailedAlarms() {
  std::size_t queueSize = GetQueueSize();
  if (queueSize == 0) return;
  for (auto clientIt : m_id2client) {
    auto beginPos = clientIt.second->GetFailedPos();
    //如果允许，一次性把过期告警全部发送完
    bool sendSuccess = true;
    while (sendSuccess && beginPos < queueSize) {
      std::vector<std::shared_ptr<TAlarmInfo>> alarmInfos;
      GetFailedAlarms(alarmInfos, beginPos);
      sendSuccess = clientIt.second->ReUploadAlarm(alarmInfos);
      if (sendSuccess) beginPos += alarmInfos.size();
    }
  }
}

void CTCCClientCenter::GetFailedAlarms(std::vector<std::shared_ptr<TAlarmInfo>>& alarmInfos, std::size_t beginPos) {
  //   std::deque<std::string> myQueue = {"aaa", "bbb", "ccc", "ddd", "eee", "fff"};
  //   int begPos = 2;
  //   for (auto it = myQueue.rbegin() + begPos - 1; it != myQueue.rend(); it++) {
  //     std::string* ptr = &(*it);
  //     cout << *ptr << endl;
  //   }
  //   result:eee ddd ccc bbb aaa
  int num = 0;
  std::lock_guard<std::mutex> lock(m_queueMtx);
  for (auto alarmIt = m_failedAlarmQueue.rbegin() + beginPos;
       alarmIt != m_failedAlarmQueue.rend() && num < m_alarmConf->maxCountPerReport; alarmIt++) {
    num++;
    alarmInfos.push_back(*alarmIt);
  }
}

//检查队列中过期的告警
void CTCCClientCenter::CheckExpiredAlarms() {
  //从队尾开始弹出连续的超时告警
  std::size_t popSize = 0;
  {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    for (auto alarmIt = m_failedAlarmQueue.rbegin(); alarmIt != m_failedAlarmQueue.rend(); alarmIt++) {
      auto alarmPtr = *alarmIt;
      auto timeHour = GetTimeSpent(alarmPtr->StartTime, 'H');
      if (timeHour < m_alarmConf->unreportedRetentionHour) break;
      Info("bnorth: alarm {} stored {}/{}(max) hours will be discarded", alarmPtr->SerialNo, timeHour,
           m_alarmConf->unreportedRetentionHour);
      popSize++;
    }
  }
  if (popSize > 0) {
    DiscardBackAlarm(popSize);
    Info("bnorth: discarded {} alarm", popSize);
    for (auto& clientIt : m_id2client) {
      clientIt.second->OnFailedQueuePop(popSize);
    }
  }
}

//检查每个客户端的失败队列标识信息并更新失败队列
//通过此方式更新队列不会添加新的告警,只会减少或重新排序
void CTCCClientCenter::CheckFailedAlarms() {
  //检查所有客户端的failedPos,取一个最小值minFailed,弹出minFailed个数的告警

  // 1-获取弹出告警数量
  std::size_t popSize = m_alarmConf->unreportedMaxCount;
  for (auto& clientIt : m_id2client) {
    if (clientIt.second->GetFailedPos() < popSize) popSize = clientIt.second->GetFailedPos();
  }

  auto queueSize = GetQueueSize();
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
  std::lock_guard<std::mutex> lock(m_queueMtx);
  for (std::size_t i = 0; i < popSize; ++i) {
    auto& alarmInfo = m_failedAlarmQueue.back();
    //检查是否还有客户端在使用,有则重新添加到队头
    bool reservedFlag = false;
    for (auto& clientIt : m_id2client) {
      if (clientIt.second->AlarmReserved(alarmInfo->SerialNo)) {
        reservedFlag = true;
        break;
      }
    }
    if (reservedFlag) m_failedAlarmQueue.push_front(alarmInfo);
    m_failedAlarmQueue.pop_back();
  }
}

//往队头添加新的告警
//为防止雪崩场景，添加新的告警时就检查是否需要丢弃队尾告警
void CTCCClientCenter::AddNewAlarm(std::shared_ptr<TAlarmInfo>& alarmInfo) {
  int currSize;
  std::string lastSerialNo;
  {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    m_failedAlarmQueue.push_front(alarmInfo);
    currSize = m_failedAlarmQueue.size();
    lastSerialNo = m_failedAlarmQueue.back()->SerialNo;
  }
  Info("bnorth: add alarm {} to failed queue, current queue size:{}", alarmInfo->SerialNo, currSize);
  if (currSize > m_alarmConf->unreportedMaxCount) {
    Info("bnorth: failed alarm queue is about to exceed {}, discard the last alarm {}", m_alarmConf->unreportedMaxCount,
         lastSerialNo);
    DiscardBackAlarm(1);
    for (auto& clientIt : m_id2client) {
      clientIt.second->OnFailedQueuePop(1);
    }
  }

  m_noEmptyVar.notify_all();
}

// 丢弃队尾的告警
void CTCCClientCenter::DiscardBackAlarm(std::size_t num) {
  std::lock_guard<std::mutex> lock(m_queueMtx);
  for (std::size_t i = 0; i < num; ++i) {
    auto& alarmInfo = m_failedAlarmQueue.back();
    for (auto& clientIt : m_id2client) {
      clientIt.second->MarkAlarmNoUsed(alarmInfo->SerialNo);
    }
    m_failedAlarmQueue.pop_back();
  }
}

std::size_t CTCCClientCenter::GetQueueSize() {
  std::lock_guard<std::mutex> lock(m_queueMtx);
  return m_failedAlarmQueue.size();
}

}  // namespace xboard
}  // namespace xbrother