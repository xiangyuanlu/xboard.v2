#pragma once
#include <cinatra.hpp>
#include <functional>
#include <shared_mutex>

#include "soap_define.h"
#include "soap_message_proxy.h"

namespace xbrother {
namespace xboard {

struct SoapResponse {
  std::shared_ptr<UserData> userData;
  int status;
  SoapResponse() : userData(nullptr), status(SoapStatusCode::init) {}
  SoapResponse(const std::shared_ptr<UserData>& _userData, int _status) : userData(_userData), status(_status) {}
};

//传入收发包的xml字符串
using RequestCallback = std::function<void(const std::string&, const std::string&)>;

class SoapClient {
 public:
  SoapClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, int defaultTimeout);
  virtual ~SoapClient() = default;

  void UpdateMessageProxy(const std::shared_ptr<SoapMessageProxy>& messageProxy);

  virtual bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp);

  virtual bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp, size_t timeOut);

  virtual bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback);

  virtual bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback,
                           size_t timeOut);

 protected:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  std::shared_ptr<cinatra::http_client> m_http_client;
  int m_defaultTimeout;

 private:
  std::shared_mutex m_mtx;  //消息代理锁
};

}  // namespace xboard
}  // namespace xbrother
