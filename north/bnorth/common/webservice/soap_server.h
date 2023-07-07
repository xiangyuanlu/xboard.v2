// B接口服务端
#pragma once

#include <cinatra.hpp>
#include <nlohmann/json.hpp>
#include <thread>

#include "soap_message_proxy.h"
#include "soap_router.h"
#include "soap_server_option.h"
#include "soap_template_mgr.h"

namespace xbrother {
namespace xboard {

class SoapServer {
 public:
  SoapServer(int threadNum, const std::string& wsdlPath);

  virtual ~SoapServer();

  virtual void Init(std::shared_ptr<SoapServerOption> serverOption);

  virtual bool Update();

  virtual bool Start();

  virtual bool Stop();

  void AddRoute(const std::string& reqName, const PkType& respType, HandleFunc func);

  void SetWhiteList(const std::vector<std::string>& whiteList);

 protected:
  virtual void InitRoute();

  virtual void InitMessageProxy();

  bool StartHttpServer();

  bool StopHttpServer();

 private:
  void RunHttpServer();

  std::string GetWsdlContent();

 protected:
  struct AccessController {
    AccessController(std::shared_ptr<SoapServerOption> serverOption) : m_serverOption(serverOption) {}
    std::shared_ptr<SoapServerOption> m_serverOption;
    bool before(cinatra::request& req, cinatra::response& resp);
  };
  std::shared_ptr<SoapServerOption> m_serverOption{nullptr};
  SoapTemplateMgr m_soapTemplateMgr;

  std::unique_ptr<SoapRouter> m_router;
  std::atomic<bool> m_runFlag;

 private:
  std::unique_ptr<cinatra::http_server> m_http_server{nullptr};
  std::thread m_listenThread;  //请求监听线程
  std::string m_wsdlAddress;
  int m_processThreadNum;
};

}  // namespace xboard
}  // namespace xbrother