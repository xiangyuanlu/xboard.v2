//添加路由和分发时必定是异步的，不需要加锁
#pragma once
#include <functional>
#include <unordered_map>

#include "soap_message_proxy.h"

namespace xbrother {
namespace xboard {

using HandleFunc = std::function<UserData(UserData&)>;
using RespHandler = std::pair<PkType, HandleFunc>;

class SoapRouter {
 public:
  SoapRouter(const std::shared_ptr<SoapMessageProxy>& messageProxy);

  void AddRoute(const std::string& reqName, const PkType& respType,
                HandleFunc func);

  void HandleRequest(const std::string_view& req, std::string& res);

 private:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  //消息类型注册表,reqName-<respType,func>
  std::unordered_map<std::string, RespHandler> m_req2respHandler;
};

}  // namespace xboard
}  // namespace xbrother