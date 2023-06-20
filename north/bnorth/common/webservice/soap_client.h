#pragma once
#include <cinatra.hpp>
#include <functional>
#include <shared_mutex>

#include "soap_define.h"
#include "soap_message_proxy.h"

namespace xbrother {
namespace xboard {

struct SoapResponse {
  std::shared_ptr<UserData> userData;  //成功时转化为UserData
  std::string_view respBody;           //源body
  int status;                          // soap状态码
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

  //一般交互使用

  virtual bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp);

  virtual bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp, size_t timeOut);

  //指定转换器

  virtual bool SendRequest(const std::string& target, const SoapMessage& req,
                           const std::shared_ptr<IStringConverter>& strCvt, SoapResponse& resp,
                           const std::shared_ptr<ISoapMessageConverter>& messageCvt);

  virtual bool SendRequest(const std::string& target, const SoapMessage& req,
                           const std::shared_ptr<IStringConverter>& strCvt, SoapResponse& resp,
                           const std::shared_ptr<ISoapMessageConverter>& messageCvt, size_t timeOut);

  //不将报文解析成userdata对象，使用回调直接获取转义后的报文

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
