/*门禁控制器业务:
1 周期事件，通过订阅获取
2 同步事件，直接通过接口调用
3 一次性异步事件，回调获取

由于接口是公用的，直接调用南向接口时不需要指定门禁控制器类型，只要转换器知道即可
*/
#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <shared_mutex>
#include <thread>

#include "abstract_dac.h"

namespace xbrother {
namespace xboard {

// 接口返回回调，参数：ResouceID，URL，ResponseBody
using DacResponseFunc = std::function<void(const AdvanceInfo&)>;
// Control等(一次性)异步请求事件，订阅返回结果
using AsyncDacEvent = std::pair<AdvanceInfo, DacResponseFunc>;

class DacMgr {
 public:
  DacMgr() : m_runFlag(false) {}
  void Clear();

 public:
  void SetAdvanceSouthFunc(std::function<int(const std::string&, std::string&)> advanceSouthFunc) {
    m_advanceSouthFunc = advanceSouthFunc;
  }

  static int SyncDacRequest(const AdvanceInfo& req, std::string& resp);

  void AddDac(const std::string& rid, const std::shared_ptr<AbstractDac>& dacPtr);

  bool AddAsyncDacRequest(const AsyncDacEvent& dacEvent);

  void SubscribeLoopEvent(const std::string& name, const DacResponseFunc& subscriberFunc);

 protected:
  void RunOneTimeEvent();

  void ProcessLoopEvent();

  void ProcessOneTimeEvent();

 protected:
  std::atomic<bool> m_runFlag;           //运行标识
  std::mutex m_runMtx;                   //运行状态锁
  std::condition_variable m_runVar;      //运行状态条件变量
  std::condition_variable m_noEmptyVar;  //一次性事件数组非空

 private:
  static std::function<int(const std::string&, std::string&)> m_advanceSouthFunc;  //南向接口

  std::unordered_map<std::string, std::shared_ptr<AbstractDac>> m_id2Dac;  // ResourceID-门禁控制器设备
  std::shared_mutex m_dacMtx;

  std::unordered_map<std::string, DacResponseFunc> m_name2Subscriber;  //周期门禁事件订阅者
  std::shared_mutex m_subscriberMtx;

  std::vector<AsyncDacEvent> m_onceTimeEvents;  //一次性事件，允许重复添加
  std::mutex m_oneTimeMtx;                      //一次性事件锁
};

}  // namespace xboard
}  // namespace xbrother