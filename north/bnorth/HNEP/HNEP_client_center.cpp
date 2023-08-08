#include "HNEP_client_center.h"

#include "HNEP_context.h"
#include "pkg/util/log/log.h"
#include "webservice/soap_util.h"

namespace xbrother {
namespace xboard {

bool HNEPClientCenter::Init(HNEPContext* context) {
  if (!context) return false;
  m_context = context;
  StartAlarmThread();
  return true;
}

bool HNEPClientCenter::AddClient(const std::string& id, const nlohmann::json& cfg) {
  auto client = std::make_shared<HNEPClient>(m_clientConf, m_fileDir + id + "/", GetQueueSize());
  if (m_id2client.empty()) m_vipID = id;
  client->Init(m_context);
  if (!client->UpdateOption(cfg)) return false;
  if (!m_id2client.emplace(id, client).second) return false;
  client->SetReconnectCallback(std::bind(&HNEPClientCenter::OnClientReconnect, this));
  // TODO注册全量设备变更
  //  m_context->resourceMgr->RegisterFinishNotice(
  //      std::bind(&HNEPClient::OnResourceChanged, client, std::placeholders::_1));
  return true;
}

void HNEPClientCenter::Clear() {
  //清理失败队列
  {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    m_failedAlarmQueue.clear();
  }
  {
    std::unique_lock<std::mutex> lock(m_buffMtx);
    m_bufferQueue.clear();
  }
  //父类清理函数
  BClientMgr<HNEPClient>::Clear();
}

//客户端重新连接时通知立即推送一次告警
void HNEPClientCenter::OnClientReconnect() { m_runVar.notify_all(); }

void HNEPClientCenter::DispatchAlarm(std::shared_ptr<TAlarm>& alarmInfo) {
  std::unique_lock<std::mutex> lock(m_buffMtx);
  m_bufferQueue.push_front(alarmInfo);
  m_buffVar.notify_all();
}

SentStatus HNEPClientCenter::GetClientsSentStatus() {
  SentStatus resStatus = SentStatus::Normal;
  for (auto& clientIt : m_id2client) {
    auto sentStatus = clientIt.second->GetSentStatus();
    if (sentStatus > resStatus) resStatus = sentStatus;
  }
  return resStatus;
}

void HNEPClientCenter::StartAlarmThread() {
  if (m_runAlarm) return;
  m_runAlarm = true;
  std::thread uploadCurrTh(&HNEPClientCenter::ProcessCurrAlarms, this);
  m_uploadCurrentThread.swap(uploadCurrTh);
  std::thread reportTh(&HNEPClientCenter::ProcessFailedAlarms, this);
  m_reportThread.swap(reportTh);
  Info(
      "bnorth: HNEPClientCenter StartAlarmThread success, maxCountPerUpload {}, bufferInterval {}ms, uploadInterval "
      "{}ms, reUploadInterval {}s, unreportedMaxCount {}, unreportedRetention {}h",
      m_context->cfg->alarmConf.maxCountPerUpload, m_context->cfg->alarmConf.bufferInterval,
      m_context->cfg->alarmConf.uploadInterval, m_context->cfg->alarmConf.reUploadInterval,
      m_context->cfg->alarmConf.unreportedMaxCount, m_context->cfg->alarmConf.unreportedRetentionHour);
}

void HNEPClientCenter::StopAlarmThread() {
  m_runAlarm = false;
  m_buffVar.notify_all();
  m_noEmptyQueueVar.notify_all();
  m_runVar.notify_all();
  if (m_uploadCurrentThread.joinable()) m_uploadCurrentThread.join();
  if (m_reportThread.joinable()) m_reportThread.join();
  Info("bnorth: HNEPClientCenter StopAlarmThread success");
}

void HNEPClientCenter::ProcessCurrAlarms() {
  pthread_setname_np(pthread_self(), "curr_alarm_th");
  Info("bnorth: processing current alarms...");
  while (m_runAlarm) {
    {
      std::unique_lock<std::mutex> lock(m_buffMtx);
      //缓冲窗口为空就一直挂起
      if (m_bufferQueue.empty()) {
        m_buffVar.wait(lock);
        if (!m_runAlarm) break;
      }
      //缓冲区达到上限，或者bufferInterval毫秒内没有产生新的告警，就推送一次告警
      if (m_bufferQueue.size() >= std::size_t(m_context->cfg->alarmConf.maxCountPerUpload) ||
          std::cv_status::timeout ==
              m_buffVar.wait_for(lock, std::chrono::milliseconds(m_context->cfg->alarmConf.bufferInterval))) {
        //未成功上传告警序号，用于减少检查时间
        std::set<std::string> alarmDirty;
        auto alarmInfos = GetCurrAlarms();
        for (auto& clientIt : m_id2client) {
          // clientIt.second->UploadCurrAlarms(alarmInfos, alarmDirty);
        }
        if (!alarmDirty.empty()) {
          //用于减少检查时间
          std::size_t currNum = 1, dirtySize = alarmDirty.size();
          std::string SerialNos;
          for (auto& alarmPtr : alarmInfos) {
            if (currNum > dirtySize) break;
            if (alarmDirty.end() != alarmDirty.find(alarmPtr->SerialNo)) {
              SerialNos = SerialNos + ' ' + alarmPtr->SerialNo;
              AddNewFailedAlarm(alarmPtr);
              currNum++;
            }
          }
          Info("bnorth: add {} alarms to failed queue, SerialNo:{}", dirtySize, SerialNos);
        }
      }
    }
    //等待下一轮
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::milliseconds(m_context->cfg->alarmConf.uploadInterval));
  }
  Info("bnorth: current alarms process thread exit");
}

void HNEPClientCenter::ProcessFailedAlarms() {
  pthread_setname_np(pthread_self(), "re_alarm_th");
  Info("bnorth: processing failed alarms...");
  while (m_runAlarm) {
    {
      std::unique_lock<std::mutex> lock(m_queueMtx);
      //队列为空就一直挂起
      if (m_failedAlarmQueue.empty()) {
        m_noEmptyQueueVar.wait(lock);
        if (!m_runAlarm) break;
      }
    }
    CheckExpiredAlarms();
    DispatchFailedAlarms();
    CheckFailedAlarms();
    if (!m_runAlarm) break;
    //等待进行下一轮
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(m_context->cfg->alarmConf.reUploadInterval));
  }
  Info("bnorth: failed alarms process thread exit");
}

//分发需要重传的告警
void HNEPClientCenter::DispatchFailedAlarms() {
  std::size_t queueSize = GetQueueSize();
  if (queueSize == 0) return;
  for (auto& clientIt : m_id2client) {
    auto beginPos = clientIt.second->GetFailedPos();
    //如果允许，一次性把过期告警全部发送完
    bool sendSuccess = true;
    while (sendSuccess && beginPos < queueSize) {
      auto alarmInfos = GetFailedAlarms(beginPos);
      // sendSuccess = clientIt.second->ReUploadAlarm(alarmInfos);
      if (sendSuccess) beginPos += alarmInfos.size();
    }
  }
}

//检查队列中过期的告警
void HNEPClientCenter::CheckExpiredAlarms() {
  //从队尾开始弹出连续的超时告警
  std::size_t popSize = 0;
  {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    for (auto alarmIt = m_failedAlarmQueue.rbegin(); alarmIt != m_failedAlarmQueue.rend(); alarmIt++) {
      auto alarmPtr = *alarmIt;
      auto timeHour = GetTimeSpent(alarmPtr->AlarmTime, 'H');
      if (timeHour < m_context->cfg->alarmConf.unreportedRetentionHour) break;
      Info("bnorth: alarm {} stored {}/{}(max) hours will be discarded", alarmPtr->SerialNo, timeHour,
           m_context->cfg->alarmConf.unreportedRetentionHour);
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
void HNEPClientCenter::CheckFailedAlarms() {
  //检查所有客户端的failedPos,取一个最小值minFailed,弹出minFailed个数的告警

  // 1-获取弹出告警数量
  std::size_t popSize = m_context->cfg->alarmConf.unreportedMaxCount;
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
void HNEPClientCenter::AddNewFailedAlarm(std::shared_ptr<TAlarm>& alarmInfo) {
  int currSize;
  std::string lastSerialNo;
  {
    std::lock_guard<std::mutex> lock(m_queueMtx);
    m_failedAlarmQueue.push_front(alarmInfo);
    currSize = m_failedAlarmQueue.size();
    lastSerialNo = m_failedAlarmQueue.back()->SerialNo;
  }
  if (currSize > m_context->cfg->alarmConf.unreportedMaxCount) {
    Info("bnorth: failed alarm queue is about to exceed {}, discard the last alarm {}",
         m_context->cfg->alarmConf.unreportedMaxCount, lastSerialNo);
    DiscardBackAlarm(1);
    for (auto& clientIt : m_id2client) {
      clientIt.second->OnFailedQueuePop(1);
    }
  }

  m_noEmptyQueueVar.notify_all();
}

// 彻底丢弃队尾的告警
void HNEPClientCenter::DiscardBackAlarm(std::size_t num) {
  std::lock_guard<std::mutex> lock(m_queueMtx);
  for (std::size_t i = 0; i < num; ++i) {
    auto& alarmInfo = m_failedAlarmQueue.back();
    for (auto& clientIt : m_id2client) {
      clientIt.second->MarkAlarmNoUsed(alarmInfo->SerialNo);
    }
    m_failedAlarmQueue.pop_back();
  }
}

std::size_t HNEPClientCenter::GetQueueSize() {
  std::lock_guard<std::mutex> lock(m_queueMtx);
  return m_failedAlarmQueue.size();
}

std::vector<std::shared_ptr<TAlarm>> HNEPClientCenter::GetCurrAlarms() {
  //在有锁处被调用，无需加锁
  std::vector<std::shared_ptr<TAlarm>> alarmInfos;
  for (int i = 0, n = m_bufferQueue.size(); i < n && i < m_context->cfg->alarmConf.maxCountPerUpload; i++) {
    alarmInfos.emplace_back(m_bufferQueue.back());
    m_bufferQueue.pop_back();
  }
  return alarmInfos;
}

std::vector<std::shared_ptr<TAlarm>> HNEPClientCenter::GetFailedAlarms(std::size_t beginPos) {
  //   std::deque<std::string> myQueue = {"aaa", "bbb", "ccc", "ddd", "eee", "fff"};
  //   int begPos = 2;
  //   for (auto it = myQueue.rbegin() + begPos - 1; it != myQueue.rend(); it++) {
  //     std::string* ptr = &(*it);
  //     cout << *ptr << endl;
  //   }
  //   result:eee ddd ccc bbb aaa
  std::vector<std::shared_ptr<TAlarm>> alarmInfos;
  int num = 0;
  std::lock_guard<std::mutex> lock(m_queueMtx);
  for (auto alarmIt = m_failedAlarmQueue.rbegin() + beginPos;
       alarmIt != m_failedAlarmQueue.rend() && num < m_context->cfg->alarmConf.maxCountPerUpload; alarmIt++) {
    num++;
    alarmInfos.push_back(*alarmIt);
  }
  return alarmInfos;
}

}  // namespace xboard
}  // namespace xbrother