

#pragma once
#include <atomic>

#include "soap_client.h"

namespace xbrother {
namespace xboard {

class SoapHookClient : public SoapClient {
 public:
  SoapHookClient(const std::shared_ptr<SoapMessageProxy>& messageProxy);

  SoapResponse SendRequest(const std::string& target, const SoapMessage& req,
                           size_t timeOut = REQUEST_TIME_OUT) override;

  inline bool Available() { return m_avaliable; }

 private:
  std::atomic<bool> m_avaliable;
};

class SoapClientFactory {
 public:
  SoapClientFactory(const std::shared_ptr<SoapMessageProxy>& messageProxy,
                    int maxNum = MAX_CLIENT_NUM);

  const std::shared_ptr<SoapClient>& GetClient();

 private:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  std::mutex m_mtx;
  std::vector<std::shared_ptr<SoapHookClient>> m_clients;
  int m_maxClientNum;
};

}  // namespace xboard
}  // namespace xbrother
