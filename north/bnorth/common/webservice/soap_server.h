// B接口服务端
#pragma once

#include <cinatra.hpp>
#include <nlohmann/json.hpp>
#include <thread>

#include "soap_message_proxy.h"
#include "soap_router.h"
#include "soap_server_conf.h"
#include "soap_template_mgr.h"

namespace xbrother {
namespace xboard {

class SoapServer {
 public:
  SoapServer(int threadNum, const std::string& wsdlPath);

  virtual ~SoapServer();

  virtual void Init(std::shared_ptr<SoapServerConf> serverConf);

  virtual bool Update();

  virtual bool Start();

  virtual bool Stop();

  void AddRoute(const std::string& reqName, const PkType& respType, HandleFunc func);

 protected:
  virtual void InitRoute();

  virtual void InitMessageProxy();

  bool StartHttpServer();

  bool StopHttpServer();

 protected:
  std::shared_ptr<SoapServerConf> m_serverConf{nullptr};
  SoapTemplateMgr soapTemplateMgr;

  std::unique_ptr<SoapRouter> m_router;

 private:
  std::unique_ptr<cinatra::http_server> m_http_server{nullptr};
  std::thread m_listenThread;  //请求监听线程
  std::atomic<bool> m_runFlag;
  int m_processThreadNum;
};

}  // namespace xboard
}  // namespace xbrother