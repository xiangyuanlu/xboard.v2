#include "dac_mgr.h"

#include "third_party/xpack-1.0.2/json.h"

namespace xbrother {
namespace xboard {

bool DacMgr::Init(INorthPlatform* pl) {
  m_lssuedDacFunc = [pl](const std::string& requestJson, std::string& response) {
    return pl->AdvanceRPCSouth(requestJson, response);
  };
}

void DacMgr::Start() {}

void DacMgr::Clear() {}

bool DacMgr::Empty() {}

//添加一个门禁控制器设备
void DacMgr::AddDac(const std::string& rid, const std::shared_ptr<AbstractDac>& dacPtr) {
  if (!dacPtr) return;
  std::lock_guard<std::shared_mutex> locker(m_dacMtx);
  m_id2Dac[rid] = dacPtr;
}

//发起一次同步请求(指定某个门禁控制器)
int DacMgr::SyncDacRequest(const AdvanceInfo& req, std::string& resp) {
  return m_lssuedDacFunc(xpack102::json::encode(req), resp);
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

//处理一次周期事件(对所有门禁控制器)
void DacMgr::ProcessLoopEvent() {
  // std::shared_lock<std::shared_mutex> locker(m_subscriberMtx);
  for (auto& dacPair : m_id2Dac) {
    AdvanceInfo resp;
    if (dacPair.second->GetDacEvents(resp)) PublishResponse(resp);
  }
}

//处理一次一次性事件(对所有门禁控制器)
void DacMgr::ProcessOneTimeEvent() {
  for (auto& onceTimeEvent : m_onceTimeEvents) {
    AdvanceInfo resp;
    SyncDacRequest(onceTimeEvent.first, resp.body);
    resp.url = onceTimeEvent.first.url;
    resp.resourceID = onceTimeEvent.first.resourceID;
    PublishResponse(resp);
  }
  m_onceTimeEvents.clear();
}

//发布接口调用返回的消息，通知订阅者处理回调函数
void DacMgr::PublishResponse(const AdvanceInfo& resp) {
  for (auto& subscriberPair : m_name2Subscriber) {
    subscriberPair.second(resp);
  }
}

}  // namespace xboard
}  // namespace xbrother