//添加路由和分发时必定是异步的，不需要加锁
#pragma once
#include <cinatra.hpp>
#include <functional>
#include <unordered_map>

#include "soap_message.h"

namespace xbrother {
namespace xboard {

class SoapMessageProxy;

using HandleFunc = std::function<std::shared_ptr<UserData>(const std::shared_ptr<UserData>&)>;

using RespHandler = std::pair<PkType, HandleFunc>;

//带有原始请求信息的处理函数
using RawHandleFunc = std::function<std::shared_ptr<UserData>(cinatra::request&, const std::shared_ptr<UserData>&)>;

using RespRawHandler = std::pair<PkType, RawHandleFunc>;

class SoapRouter {
 public:
  SoapRouter() = default;
  SoapRouter(const std::shared_ptr<SoapMessageProxy>& messageProxy);

  void InitMessageProxy(const std::shared_ptr<SoapMessageProxy>& messageProxy) { m_messageProxy = messageProxy; }

  void AddRoute(const std::string& reqName, const PkType& respType, HandleFunc func);

  void AddRawRoute(const std::string& reqName, const PkType& respType, RawHandleFunc func);

  inline void SetMessageFilter(HandleFunc func) { m_messageFilter = func; }

  bool HandleRequest(cinatra::request& req, std::string& res);

 private:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  //消息类型注册表,reqName-<respType,func>
  std::unordered_map<std::string, RespHandler> m_req2respHandler;
  //带有原始信息的消息类型注册表,reqName-<respType,func>
  std::unordered_map<std::string, RespRawHandler> m_rawReq2respHandler;

  HandleFunc m_messageFilter;  //消息过滤器,在分发之前处理
};

}  // namespace xboard
}  // namespace xbrother