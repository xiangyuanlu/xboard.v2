// 未成功上报告警使用队列存储(失败队列).所有从偏移开始的告警,一定已经被客户端标识过了
// 由于通信中断或SC异常导致的告警上报失败,直接添加到队头
// 每个客户端标识已经发送成功的告警在失败队列中的位置(失败队列偏移),以及失败告警id-次数的map(失败map)
// 当所有客户端的失败队列偏移不为0时,出队最大失败队列量的数据同时重置偏移(失败队列偏移-出队偏移量)
// 每隔一定时间检查失败队列,失败队列偏移和失败map,如果在所有客户端中该map中次数大于3,则直接删除
// 每个客户端先检查map是否需要发送,然后从失败队列偏移开始发送最大告警数的告警
// 如果客户端发送该告警数据失败,修改该告警的次数标识并出队;如果在所有客户端标识中小于3,重新添加到队头

// TODO 告警推送和重传作为子模块

// 客户端业务拓展中心
#pragma once
#include <condition_variable>
#include <deque>

#include "CTCC_client.h"
#include "CTCC_message.h"
#include "src/b_client_mgr.h"

namespace xbrother {
namespace xboard {

class CTCCContext;

class CTCCClientCenter : public BClientMgr<CTCCClient> {
 public:
  CTCCClientCenter(const ClientConf& conf, const std::string& fileDir)
      : BClientMgr(conf, fileDir), m_runAlarm(false), m_context(nullptr) {}

  //初始化时直接启动
  bool Init(CTCCContext* context);

  bool AddClient(const std::string& id, const nlohmann::json& cfg);

  void Clear();

  void OnClientReconnect();

  void DispatchAlarm(std::shared_ptr<TAlarmInfo>& alarmInfo);

  SentStatus GetClientsSentStatus();

  void StartAlarmThread();

  void StopAlarmThread();

 private:
  void ProcessCurrAlarms();

  void ProcessFailedAlarms();

  void DispatchFailedAlarms();

  void CheckExpiredAlarms();

  void CheckFailedAlarms();

  void AddNewFailedAlarm(std::shared_ptr<TAlarmInfo>& alarmInfo);

  void DiscardBackAlarm(std::size_t num);

  std::size_t GetQueueSize();

  std::vector<std::shared_ptr<TAlarmInfo>> GetCurrAlarms();

  std::vector<std::shared_ptr<TAlarmInfo>> GetFailedAlarms(std::size_t beginPos);

 private:
  std::atomic<bool> m_runAlarm;       //运行状态
  std::thread m_uploadCurrentThread;  //即时告警上报线程
  std::thread m_reportThread;         //告警重传线程

  std::deque<std::shared_ptr<TAlarmInfo>> m_bufferQueue;  //单次告警缓冲窗口，减少发送单个告警的CPU浪费
  std::mutex m_buffMtx;                                   //缓冲窗口互斥量
  std::condition_variable m_buffVar;                      //缓冲窗口条件变量

  std::deque<std::shared_ptr<TAlarmInfo>> m_failedAlarmQueue;  //上报失败的告警队列,从front添加,end弹出
  std::mutex m_queueMtx;                                       //队列互斥量
  std::condition_variable m_noEmptyQueueVar;                   //队列非空条件变量
  std::mutex m_runMtx;                                         //运行状态互斥量
  std::condition_variable m_runVar;                            //运行状态条件变量

  CTCCContext* m_context;
};

}  // namespace xboard
}  // namespace xbrother