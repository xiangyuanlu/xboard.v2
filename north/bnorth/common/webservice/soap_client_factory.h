

#pragma once
#include <atomic>

#include "soap_client.h"

namespace xbrother {
namespace xboard {

//应对多线程应用，带可用性标识位
class SoapHookClient : public SoapClient {
 public:
  SoapHookClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, int defaultTimeout);

  bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp) override;

  bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp, size_t timeOut) override;

  bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback) override;

  bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback,
                   size_t timeOut) override;

  inline bool Available() { return m_avaliable; }

 private:
  std::atomic<bool> m_avaliable;
};

//维护有限个客户端，防止无限制创建client导致fd耗尽
class SoapClientFactory {
 public:
  SoapClientFactory() = default;
  SoapClientFactory(int maxNum, int defaultTimeOut);
  SoapClientFactory(const std::shared_ptr<SoapMessageProxy>& messageProxy, int maxNum, int defaultTimeOut);

  void UpdateMessageProxy(const std::shared_ptr<SoapMessageProxy>& messageProxy);

  std::shared_ptr<SoapClient> GetClient();

 private:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  std::mutex m_mtx;
  std::vector<std::shared_ptr<SoapHookClient>> m_clients;
  int m_maxClientNum;
  int m_defaultTimeout;
};

}  // namespace xboard
}  // namespace xbrother
