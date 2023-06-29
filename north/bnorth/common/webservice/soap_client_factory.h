

#pragma once
#include <atomic>

#include "soap_client.h"

namespace xbrother {
namespace xboard {

//应对多线程应用，带可用性标识位
class SoapHookClient : public SoapClient {
 public:
  SoapHookClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, int defaultTimeout);

  //一般交互使用

  bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp) override;

  bool SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& resp, size_t timeOut) override;

  //指定转换器

  bool SendRequest(const std::string& target, const SoapMessage& req, const std::shared_ptr<IStringConverter>& strCvt,
                   SoapResponse& resp, const std::shared_ptr<ISoapMessageConverter>& messageCvt);

  bool SendRequest(const std::string& target, const SoapMessage& req, const std::shared_ptr<IStringConverter>& strCvt,
                   SoapResponse& resp, const std::shared_ptr<ISoapMessageConverter>& messageCvt, size_t timeOut);

  //不将报文解析成userdata对象，使用回调直接获取转义后的报文

  bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback) override;

  bool SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback,
                   size_t timeOut) override;

  inline bool Available() { return m_avaliable; }

 private:
  std::atomic<bool> m_avaliable;
};

//维护有限个客户端，防止无限制创建client导致fd耗尽
//！！！http_client实际上不支持发向多个URL
class SoapClientFactory {
 public:
  SoapClientFactory() = default;
  SoapClientFactory(int maxNum, int defaultTimeOut);
  SoapClientFactory(const std::shared_ptr<SoapMessageProxy>& messageProxy, int maxNum, int defaultTimeOut);

  void UpdateMessageProxy(const std::shared_ptr<SoapMessageProxy>& messageProxy);
  const std::shared_ptr<SoapMessageProxy>& GetMessageProxy() { return m_messageProxy; }

  std::shared_ptr<SoapHookClient> GetClient(const std::string& target);
  void Clear();

 private:
  std::shared_ptr<SoapMessageProxy> m_messageProxy;
  std::mutex m_mtx;
  std::unordered_map<std::string, std::vector<std::shared_ptr<SoapHookClient>>> m_url2clients;
  int m_maxClientNum;
  int m_defaultTimeout;
};

}  // namespace xboard
}  // namespace xbrother
