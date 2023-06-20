#include "soap_client_factory.h"

namespace xbrother {
namespace xboard {

SoapHookClient::SoapHookClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, int defaultTimeout)
    : SoapClient(messageProxy, defaultTimeout), m_avaliable(true) {}

bool SoapHookClient::SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp) {
  m_avaliable = false;
  auto res = SoapClient::SendRequest(target, req, resp);
  m_avaliable = true;
  return res;
}

bool SoapHookClient::SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp,
                                 size_t timeOut) {
  m_avaliable = false;
  auto res = SoapClient::SendRequest(target, req, resp, timeOut);
  m_avaliable = true;
  return res;
}

bool SoapHookClient::SendRequest(const std::string& target, const SoapMessage& req,
                                 const std::shared_ptr<IStringConverter>& strCvt, SoapResponse& resp,
                                 const std::shared_ptr<ISoapMessageConverter>& messageCvt) {
  m_avaliable = false;
  auto res = SoapClient::SendRequest(target, req, strCvt, resp, messageCvt);
  m_avaliable = true;
  return res;
}

bool SoapHookClient::SendRequest(const std::string& target, const SoapMessage& req,
                                 const std::shared_ptr<IStringConverter>& strCvt, SoapResponse& resp,
                                 const std::shared_ptr<ISoapMessageConverter>& messageCvt, size_t timeOut) {
  m_avaliable = false;
  auto res = SoapClient::SendRequest(target, req, strCvt, resp, messageCvt, timeOut);
  m_avaliable = true;
  return res;
}

bool SoapHookClient::SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback) {
  m_avaliable = false;
  auto res = SoapClient::SendRequest(target, req, reqCallback);
  m_avaliable = true;
  return res;
}

bool SoapHookClient::SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback,
                                 size_t timeOut) {
  m_avaliable = false;
  auto res = SoapClient::SendRequest(target, req, reqCallback, timeOut);
  m_avaliable = true;
  return res;
}

SoapClientFactory::SoapClientFactory(int maxNum, int defaultTimeOut)
    : m_maxClientNum(maxNum), m_defaultTimeout(defaultTimeOut) {}

SoapClientFactory::SoapClientFactory(const std::shared_ptr<SoapMessageProxy>& messageProxy, int maxNum,
                                     int defaultTimeOut)
    : m_messageProxy(messageProxy), m_maxClientNum(maxNum), m_defaultTimeout(defaultTimeOut) {}

void SoapClientFactory::UpdateMessageProxy(const std::shared_ptr<SoapMessageProxy>& messageProxy) {
  std::lock_guard<std::mutex> locker(m_mtx);
  m_messageProxy = messageProxy;
  for (auto& clientsIt : m_url2clients) {
    for (auto& client : clientsIt.second) {
      client->UpdateMessageProxy(messageProxy);
    }
  }
}

//总是返回第一个最空闲的客户端
std::shared_ptr<SoapHookClient> SoapClientFactory::GetClient(const std::string& target) {
  std::lock_guard<std::mutex> locker(m_mtx);
  auto clientsIt = m_url2clients.find(target);
  if (clientsIt == m_url2clients.end()) {
    auto soapClient = std::make_shared<SoapHookClient>(m_messageProxy, m_defaultTimeout);
    m_url2clients[target] = {soapClient};
    return soapClient;
  } else {
    auto& clients = clientsIt->second;
    for (auto soapClient : clients) {
      if (soapClient->Available()) return soapClient;
    }
    int clientNum = clients.size();
    if (clientNum < m_maxClientNum) {
      auto soapClient = std::make_shared<SoapHookClient>(m_messageProxy, m_defaultTimeout);
      clients.emplace_back(soapClient);
      return clients.back();
    }
    return clients.front();
  }
}

void SoapClientFactory::Clear() {
  std::lock_guard<std::mutex> locker(m_mtx);
  m_url2clients.clear();
}

}  // namespace xboard
}  // namespace xbrother
