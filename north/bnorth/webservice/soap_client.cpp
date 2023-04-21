#include "soap_client.h"

namespace xbrother {
namespace xboard {

SoapClient::SoapClient(const std::shared_ptr<SoapMessageProxy>& messageProxy)
    : m_messageProxy(messageProxy) {}

SoapClient::~SoapClient() {}

SoapResponse SoapClient::SendRequest(const std::string& target,
                                     const SoapMessage& req, size_t timeOut) {
  auto resp = m_http_client.post(target, m_messageProxy->Encode(req), timeOut);
  if (resp.status != SoapStatus::ok) return SoapResponse(nullptr, resp.status);
  return SoapResponse(std::shared_ptr<UserData>(
                          m_messageProxy->Decode(resp.resp_body).GetUserData()),
                      SoapStatus::ok);
}

}  // namespace xboard
}  // namespace xbrother