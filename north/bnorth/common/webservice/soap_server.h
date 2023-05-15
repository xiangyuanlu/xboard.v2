// B接口服务端
#pragma once

#include <cinatra.hpp>
#include <nlohmann/json.hpp>
#include <thread>

#include "soap_define.h"
#include "soap_message_proxy.h"
#include "soap_router.h"
#include "soap_template.h"

namespace xbrother {
namespace xboard {

class SoapServer {
 public:
  SoapServer(int threadNum = DEFAULT_PROCESS_THREAD_NUM);

  virtual ~SoapServer();

  virtual void InitRoute();

  virtual bool UpdateOption(const nlohmann::json& sourceJson);

  virtual bool Start();

  virtual bool Stop();

  void AddRoute(const std::string& reqName, const PkType& respType, HandleFunc func);

  bool UpdateInputTemplate(const std::string& tempStr);

  bool UpdateOutputTemplate(const std::string& tempStr);

 protected:
  virtual void UpdateMessageProxy();

  bool UpdateHttpServer();

  bool StartHttpServer();

  bool StopHttpServer();

 protected:
  SoapServerConf m_cfg;

  std::unique_ptr<SoapRouter> m_router;

  std::shared_ptr<SoapTemplate> m_inputTemplate;
  std::shared_ptr<SoapTemplate> m_outputTemplate;

 private:
  std::unique_ptr<cinatra::http_server> m_http_server{nullptr};
  std::thread m_listenThread;  //请求监听线程
  std::atomic<bool> m_runFlag;
  int m_processThreadNum;
};

}  // namespace xboard
}  // namespace xbrother