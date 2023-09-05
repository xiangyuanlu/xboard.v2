#include "dac_mgr.h"

#include "pkg/util/log/log.h"
#include "xpack-1.0.2/json.h"

namespace xbrother {
namespace xboard {

void DacMgr::Clear() {
  std::lock_guard<std::shared_mutex> locker(m_dacMtx);
  m_id2Dac.clear();
}

//发起一次同步请求(指定某个门禁控制器)
int DacMgr::SyncDacRequest(const AdvanceInfo& req, std::string& resp) {
  if (m_advanceSouthFunc) {
    std::string reqStr = xpack102::json::encode(req);
    OpDebug("bnorth-dac:request body:{}\n", reqStr);
    auto ret = m_advanceSouthFunc(reqStr, resp);
    OpDebug("bnorth-dac:response body:{}\n", resp);
    return ret;
  }
  return 1;  // UNKNOW_ERROR
}

//添加一个门禁控制器设备
void DacMgr::AddDac(const std::string& rid, const std::shared_ptr<AbstractDac>& dacPtr) {
  if (!dacPtr) return;
  std::lock_guard<std::shared_mutex> locker(m_dacMtx);
  m_id2Dac[rid] = dacPtr;
}

//添加异步事件(指定某个门禁控制器)
bool DacMgr::AddAsyncDacRequest(const AsyncDacEvent& dacEvent) {
  if (!dacEvent.second) return false;
  {
    std::lock_guard<std::mutex> locker(m_oneTimeMtx);
    m_onceTimeEvents.emplace_back(dacEvent);
  }
  m_noEmptyVar.notify_all();
  return true;
}

//添加周期事件订阅者(对所有门禁控制器)
void DacMgr::SubscribeLoopEvent(const std::string& name, const DacResponseFunc& subscriberFunc) {
  if (subscriberFunc) {
    std::lock_guard<std::shared_mutex> locker(m_subscriberMtx);
    m_name2Subscriber[name] = subscriberFunc;
  }
}

//通知机制处理门禁请求
void DacMgr::RunOneTimeEvent() {
  pthread_setname_np(pthread_self(), "dac_once_event");
  while (m_runFlag) {
    ProcessOneTimeEvent();
    std::unique_lock<std::mutex> lock(m_oneTimeMtx);
    //没有事件就一直挂起
    m_noEmptyVar.wait(lock);
  }
  Info("bnorth: dac request process thread exit");
}

//处理一次周期事件(对所有门禁控制器)
void DacMgr::ProcessLoopEvent() {
  // std::shared_lock<std::shared_mutex> locker(m_subscriberMtx);
  for (auto& dacPair : m_id2Dac) {
    AdvanceInfo resp;
    if (dacPair.second->GetDacEvents(resp)) {
      //通知所有订阅者处理周期事件
      for (auto& subscriberPair : m_name2Subscriber) {
        subscriberPair.second(resp);
      }
    }
  }
}

//处理一次一次性事件(对所有门禁控制器)
void DacMgr::ProcessOneTimeEvent() {
  if (m_onceTimeEvents.empty()) return;
  for (auto& onceTimeEvent : m_onceTimeEvents) {
    AdvanceInfo resp;
    SyncDacRequest(onceTimeEvent.first, resp.body);
    resp.url = onceTimeEvent.first.url;
    resp.resourceID = onceTimeEvent.first.resourceID;
    onceTimeEvent.second(resp);
  }
  m_onceTimeEvents.clear();
}

}  // namespace xboard
}  // namespace xbrother