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
#include "internal/pkg/platform/platform.h"
using LssuedDacFunc = std::function<int(const std::string&, std::string&)>;

namespace xbrother {
namespace xboard {

// 接口返回回调，参数：ResouceID，URL，ResponseBody
using DacResponseFunc = std::function<void(const AdvanceInfo&)>;
// Control等(一次性)异步请求事件，订阅返回结果
using AsyncDacEvent = std::pair<AdvanceInfo, DacResponseFunc>;

class DacMgr {
 public:
  bool Init(INorthPlatform* pl);

  void Start();

  void Clear();

  bool Empty();

 public:
  void AddDac(const std::string& rid, const std::shared_ptr<AbstractDac>& dacPtr);

  int SyncDacRequest(const AdvanceInfo& req, std::string& resp);

  bool AddAsyncDacRequest(const AsyncDacEvent& dacEvent);

  void SubscribeLoopEvent(const std::string& name, const DacResponseFunc& subscriberFunc);

 protected:
  void ProcessLoopEvent();

  void ProcessOneTimeEvent();

 private:
  void PublishResponse(const AdvanceInfo& resp);

 private:
  std::unordered_map<std::string, std::shared_ptr<AbstractDac>> m_id2Dac;  // ResourceID-门禁控制器设备
  std::shared_mutex m_dacMtx;
  std::unordered_map<std::string, DacResponseFunc> m_name2Subscriber;  //周期门禁事件订阅者
  std::shared_mutex m_subscriberMtx;
  std::vector<AsyncDacEvent> m_onceTimeEvents;  //一次性事件，允许重复添加
  std::mutex m_oneTimeMtx;                      //一次性事件锁
  std::condition_variable m_noEmptyVar;         //一次性事件数组非空
  std::atomic<bool> m_runFlag;                  //运行标识
  std::mutex m_runMtx;                          //运行状态锁
  std::condition_variable m_runVar;             //运行状态条件变量
  LssuedDacFunc m_lssuedDacFunc;
};

}  // namespace xboard
}  // namespace xbrother