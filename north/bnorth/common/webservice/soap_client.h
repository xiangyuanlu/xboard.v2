#pragma once
#include <cinatra.hpp>

#include "soap_define.h"
#include "soap_message_proxy.h"
namespace xbrother {
namespace xboard {

struct SoapResponse {
  std::shared_ptr<UserData> userData;
  int status;
  SoapResponse() : userData(nullptr), status(SoapStatusCode::init) {}
  SoapResponse(const std::shared_ptr<UserData>& _userData, int _status)
      : userData(_userData), status(_status) {}
};

class SoapClient {
 public:
  SoapClient(const std::shared_ptr<SoapMessageProxy>& messageProxy);
  virtual ~SoapClient();

  virtual SoapResponse SendRequest(const std::string& target,
                                   const SoapMessage& req,
                                   size_t timeOut = REQUEST_TIME_OUT);

 protected:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  std::shared_ptr<cinatra::http_client> m_http_client;
};

}  // namespace xboard
}  // namespace xbrother
