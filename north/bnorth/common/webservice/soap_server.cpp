#include "soap_server.h"

#include "pkg/util/log/log.h"
#include "soap_util.h"

namespace xbrother {
namespace xboard {

SoapServer::SoapServer(int threadNum) : m_runFlag(false), m_processThreadNum(threadNum) {
  m_inputTemplate = std::make_shared<SoapTemplate>();
  m_outputTemplate = std::make_shared<SoapTemplate>();
  m_router = std::make_unique<SoapRouter>();
  m_http_server = std::make_unique<cinatra::http_server>(m_processThreadNum);
}

SoapServer::~SoapServer() {
  m_runFlag = false;
  StopHttpServer();
}

void SoapServer::InitRoute() {}

//加载参数页面配置参数。通过这个接口更新参数，必须重启服务
bool SoapServer::UpdateOption(const nlohmann::json &sourceJson) {
  if (!LoadServerConfFromJSON(sourceJson, m_cfg)) return false;
  if (!m_inputTemplate->Parse(m_cfg.msgTempConf.inputTemplate) ||
      !m_outputTemplate->Parse(m_cfg.msgTempConf.outputTemplate)) {
    return false;
  }
  UpdateMessageProxy();
  UpdateHttpServer();
  return true;
}

// 必须在加载参数之后调用。PS:在子线程中监听请求接口
bool SoapServer::Start() {
  if (m_runFlag) Stop();
  return StartHttpServer();
}

bool SoapServer::Stop() { return StopHttpServer(); }

void SoapServer::AddRoute(const std::string &reqName, const PkType &respType, HandleFunc func) {
  m_router->AddRoute(reqName, respType, func);
}

bool SoapServer::UpdateInputTemplate(const std::string &tempStr) { return m_inputTemplate->Parse(tempStr); }

bool SoapServer::UpdateOutputTemplate(const std::string &tempStr) { return m_outputTemplate->Parse(tempStr); }

//初始化消息代理，指定格式转化器(编解码)
void SoapServer::UpdateMessageProxy() {
  auto messageProxy = std::make_shared<SoapMessageProxy>(std::make_unique<StringConverter>(m_outputTemplate),
                                                         std::make_unique<SoapMessageConverter>(m_inputTemplate));
  m_router->SetMessageProxy(messageProxy);
}

bool SoapServer::UpdateHttpServer() {
  m_http_server->set_http_handler<cinatra::http_method::GET, cinatra::http_method::POST>(
      m_cfg.address, [this](const cinatra::request &req, cinatra::response &res) mutable {
        res.add_header("Content-Type", "text/xml");
        std::string result;
        if (m_router->HandleRequest(req.body(), result)) {
          res.set_status_and_content(cinatra::status_type::ok, std::move(result));
          return;
        }

        res.set_status_and_content(cinatra::status_type::bad_request, "bad request");
      });
  return true;
}

bool SoapServer::StartHttpServer() {
  if (!m_http_server) return false;
  if (!m_http_server->listen(std::string_view(m_cfg.port.c_str(), m_cfg.port.length()))) {
    return false;
  }
  Info("bnorth: server listen at 0.0.0.0:{}", m_cfg.port + m_cfg.address);
  std::thread listenThread([this]() {
    m_runFlag = true;
    m_http_server->run();
    // run为阻塞函数，退出时表示服务停止
    m_runFlag = false;
  });
  m_listenThread.swap(listenThread);

  return true;
}

bool SoapServer::StopHttpServer() {
  m_http_server->stop();
  if (m_listenThread.joinable()) m_listenThread.join();
  return true;
}

}  // namespace xboard
}  // namespace xbrother