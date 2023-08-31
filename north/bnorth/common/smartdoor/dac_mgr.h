/*门禁控制器业务:
1 周期事件，通过订阅获取
2 同步事件，直接通过接口调用
3 一次性异步事件，回调获取

由于接口是公用的，直接调用南向接口时不需要指定门禁控制器类型，只要转换器知道即可
*/
#pragma once

#include <functional>
#include <memory>
#include <shared_mutex>

#include "abstract_dac.h"
#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

struct AdvanceRequestInfo {
  std::string param;        //参数，这里填写reid
  std::string url;          //地址url，这里填写请求地址
  std::string requestBody;  //请求参数放这里
  XPACK(O(param, url, requestBody));
};

// 接口返回回调，参数：ResouceID，URL，ResponseBody
using ResponseCallback = std::function<void(const std::string&, const std::string&, const std::string&)>;
// Control等(一次性)异步请求事件，订阅返回结果
using AsyncDacEvent = std::pair<AdvanceRequestInfo, ResponseCallback>;

class DacMgr {
 public:
  bool Init();

  void Clear();

  bool Empty();

 public:
  void AddDac(const std::string& rid, const std::shared_ptr<AbstractDac>& dacPtr);

  int SyncDacRequest(const AdvanceRequestInfo& req, std::string& resp);

  bool AddAsyncDacRequest(const AsyncDacEvent& dacEvent);

  void SubscribeLoopEvent(const std::string& name, const ResponseCallback& subscriberFunc);

 protected:
  void ProcessLoopEvent();

  void ProcessOneTimeEvent();

 private:
  std::unordered_map<std::string, std::shared_ptr<AbstractDac>> m_id2Dac;  // ResourceID-门禁控制器设备
  std::shared_mutex m_dacMtx;
  std::unordered_map<std::string, ResponseCallback> m_name2Subscriber;  //周期门禁事件订阅者
  std::mutex m_subscriberMtx;
  std::vector<AsyncDacEvent> m_onceTimeEvents;  //一次性事件，允许重复添加
  std::mutex m_oneTimeMtx;
};

}  // namespace xboard
}  // namespace xbrother