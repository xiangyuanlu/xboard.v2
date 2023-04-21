// B接口服务端
#pragma once

#include <unordered_map>

#include "cinatra.hpp"
#include "soap_message_proxy.h"
#include "soap_router.h"
#include "template_manager.h"

namespace xbrother {
namespace xboard {

class SoapServer {
 public:
  SoapServer();
  virtual ~SoapServer();

  virtual bool Init();

  virtual bool Start();

  virtual bool Stop();

 protected:
  void AddRoute(const std::string& reqName, const PkType& respType,
                HandleFunc func);

  void InitHttpServer();

  bool StartHttpServer();

  bool StopHttpServer();

 private:
  TemplateManager m_templateManager;
  cinatra::http_server m_http_server;
  std::unique_ptr<SoapRouter> m_router;
};

class XXXServer : SoapServer {
  virtual bool Init();

  virtual bool Start();

  virtual bool Stop();
};

}  // namespace xboard
}  // namespace xbrother