#pragma once
#include "soap_message_proxy.h"

namespace xbrother {
namespace xboard {

class SoapClient {
 public:
  SoapClient(const std::shared_ptr<SoapMessageProxy>& messageProxy);
  virtual ~SoapClient();

  virtual SoapResponse SendRequest(const std::string& target,
                                   const SoapMessage& req,
                                   size_t timeOut = REQUEST_TIME_OUT);

 protected:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  cinatra::http_client m_http_client;
};

}  // namespace xboard
}  // namespace xbrother
