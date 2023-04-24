// B接口服务端
#pragma once

#include <cinatra.hpp>

#include "soap_message_proxy.h"
#include "soap_router.h"
#include "soap_template.h"

namespace xbrother {
namespace xboard {

struct TemplateConf {
  std::string inputTemplate;
  std::string outputTemplate;
};

struct SoapServerConf {
  std::string address;
  std::string port;
  int threadNum;
  TemplateConf msgTempConf;
};

class SoapServer {
 public:
  SoapServer();

  virtual ~SoapServer();

  virtual bool Init(const std::shared_ptr<SoapServerConf>& cfg);

  virtual bool Start();

  virtual bool Stop();

  void AddRoute(const std::string& reqName, const PkType& respType,
                HandleFunc func);

  bool UpdateInputTemplate(const std::string& tempStr);

  bool UpdateOutputTemplate(const std::string& tempStr);

 protected:
  bool InitCfg();

  bool InitHttpServer();

  bool StartHttpServer();

  bool StopHttpServer();

 protected:
  std::shared_ptr<SoapServerConf> m_cfg{nullptr};
  std::unique_ptr<SoapRouter> m_router;

 private:
  std::unique_ptr<cinatra::http_server> m_http_server{nullptr};

  std::shared_ptr<SoapTemplate> m_inputTemplate;
  std::shared_ptr<SoapTemplate> m_outputTemplate;
  std::atomic<bool> m_runFlag;
};

}  // namespace xboard
}  // namespace xbrother