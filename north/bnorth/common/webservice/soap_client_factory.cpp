#include "soap_client_factory.h"

namespace xbrother {
namespace xboard {

SoapHookClient::SoapHookClient(
    const std::shared_ptr<SoapMessageProxy>& messageProxy)
    : SoapClient(messageProxy) {}

SoapResponse SoapHookClient::SendRequest(const std::string& target,
                                         const SoapMessage& req,
                                         size_t timeOut) {
  m_avaliable = false;
  auto resp = SoapClient::SendRequest(target, req, timeOut);
  m_avaliable = true;
  return resp;
}

SoapClientFactory::SoapClientFactory(
    const std::shared_ptr<SoapMessageProxy>& messageProxy, int maxNum)
    : m_messageProxy(messageProxy), m_maxClientNum(maxNum) {}

//总是返回第一个最空闲的客户端
const std::shared_ptr<SoapClient>& SoapClientFactory::GetClient() {
  std::lock_guard<std::mutex> locker(m_mtx);
  for (const auto& soapClient : m_clients) {
    if (soapClient->Available()) return soapClient;
  }
  if (m_clients.size() < m_maxClientNum) {
    auto soapClient = std::make_shared<SoapHookClient>(m_messageProxy);
    m_clients.emplace_back(soapClient);
    return m_clients.back();
  }
  return m_clients.front();
}

}  // namespace xboard
}  // namespace xbrother
