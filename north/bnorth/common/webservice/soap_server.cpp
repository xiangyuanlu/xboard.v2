#include "soap_server.h"

#include "pkg/util/log/log.h"
#include "soap_message_proxy.h"

namespace xbrother {
namespace xboard {

SoapServer::SoapServer() : m_runFlag(false) {
  m_inputTemplate = std::make_shared<SoapTemplate>();
  m_outputTemplate = std::make_shared<SoapTemplate>();
  m_router = std::make_unique<SoapRouter>();
}

SoapServer::~SoapServer() {
  if (m_http_server) m_http_server->stop();
  m_runFlag = false;
}

bool SoapServer::Init(const std::shared_ptr<SoapServerConf> &cfg) {
  m_cfg = cfg;
  if (!InitCfg()) return false;
  InitHttpServer();
  return true;
}

// PS:阻塞服务，如需要 自行使用子线程启动
bool SoapServer::Start() {
  if (m_runFlag) Stop();
  return StartHttpServer();
}

bool SoapServer::Stop() { return StopHttpServer(); }

void SoapServer::AddRoute(const std::string &reqName, const PkType &respType,
                          HandleFunc func) {
  m_router->AddRoute(reqName, respType, func);
}

bool SoapServer::UpdateInputTemplate(const std::string &tempStr) {
  return m_inputTemplate->Parse(tempStr);
}

bool SoapServer::UpdateOutputTemplate(const std::string &tempStr) {
  return m_outputTemplate->Parse(tempStr);
}

bool SoapServer::InitCfg() {
  if (!UpdateInputTemplate(m_cfg->msgTempConf.inputTemplate) ||
      !UpdateOutputTemplate(m_cfg->msgTempConf.outputTemplate)) {
    return false;
  }
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::move(std::make_unique<StringConverter>(m_outputTemplate)),
      std::move(std::make_unique<SoapMessageConverter>(m_inputTemplate)));

  m_router->SetMessageProxy(messageProxy);

  return true;
}

bool SoapServer::InitHttpServer() {
  m_http_server = std::make_unique<cinatra::http_server>(m_cfg->threadNum);
  m_http_server
      ->set_http_handler<cinatra::http_method::GET, cinatra::http_method::POST>(
          m_cfg->address,
          [this](const cinatra::request &req, cinatra::response &res) mutable {
            std::string result;
            if (m_router->HandleRequest(req.body(), result)) {
              res.set_status_and_content(cinatra::status_type::ok,
                                         std::move(result));
              return;
            }
            res.set_status_and_content(cinatra::status_type::bad_request,
                                       "bad request");
          });
  return true;
}

bool SoapServer::StartHttpServer() {
  if (!m_http_server) return false;
  if (!m_http_server->listen(
          std::string_view(m_cfg->port.c_str(), m_cfg->port.length()))) {
    return false;
  }
  m_runFlag = true;
  m_http_server->run();
  // run为阻塞函数，退出时表示服务停止
  m_runFlag = false;
  return true;
}

bool SoapServer::StopHttpServer() {
  m_http_server->stop();
  m_runFlag = false;
  return true;
}

}  // namespace xboard
}  // namespace xbrother