#include "dac_mgr.h"

namespace xbrother {
namespace xboard {

bool DacMgr::Init() {}

void DacMgr::Clear() {}

bool DacMgr::Empty() {}

//添加一个门禁控制器设备
void DacMgr::AddDac(const std::string& rid, const std::shared_ptr<AbstractDac>& dacPtr) {
  if (!dacPtr) return;
  std::lock_guard<std::shared_mutex> locker(m_dacMtx);
  m_id2Dac[rid] = dacPtr;
}

//发起一次同步请求(指定某个门禁控制器)
int DacMgr::SyncDacRequest(const AdvanceRequestInfo& req, std::string& resp) {}

//添加异步事件(指定某个门禁控制器)
bool DacMgr::AddAsyncDacRequest(const AsyncDacEvent& dacEvent) {
  if (!dacEvent.second) return false;
  std::lock_guard<std::mutex> locker(m_oneTimeMtx);
  m_onceTimeEvents.emplace_back(dacEvent);
  return true;
}

//添加周期事件订阅者(对所有门禁控制器)
void DacMgr::SubscribeLoopEvent(const std::string& name, const DacResponseFunc& subscriberFunc) {
  if (subscriberFunc) {
    std::lock_guard<std::mutex> locker(m_subscriberMtx);
    m_name2Subscriber[name] = subscriberFunc;
  }
}

//处理一次周期事件(对所有门禁控制器)
void DacMgr::ProcessLoopEvent() {}

//处理一次一次性事件(对所有门禁控制器)
void DacMgr::ProcessOneTimeEvent() {}

}  // namespace xboard
}  // namespace xbrother