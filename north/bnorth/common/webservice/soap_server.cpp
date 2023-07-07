#include "soap_server.h"

#include "pkg/util/log/log.h"
#include "soap_util.h"

namespace xbrother {
namespace xboard {

SoapServer::SoapServer(int threadNum, const std::string &wsdlPath)
    : m_soapTemplateMgr(wsdlPath), m_runFlag(false), m_processThreadNum(threadNum) {
  m_router = std::make_unique<SoapRouter>();
}

SoapServer::~SoapServer() {
  m_runFlag = false;
  StopHttpServer();
}

void SoapServer::Init(std::shared_ptr<SoapServerOption> serverOption) {
  m_serverOption = serverOption;
  InitMessageProxy();
  InitRoute();
}

bool SoapServer::Update() {
  if (m_serverOption->inputTemplate.empty() || m_serverOption->outputTemplate.empty()) {
    if (!m_soapTemplateMgr.UpdateFromWSDL()) return false;
    m_soapTemplateMgr.GetSourceTemplate(m_serverOption->inputTemplate, m_serverOption->outputTemplate);
  } else {
    if (!m_soapTemplateMgr.UpdateTemplate(m_serverOption->inputTemplate, m_serverOption->inputTemplate)) return false;
  }
  return true;
}

// 必须在加载参数之后调用。PS:在子线程中监听请求接口
bool SoapServer::Start() {
  if (m_runFlag) StopHttpServer();
  return StartHttpServer();
}

bool SoapServer::Stop() {
  {
    std::lock_guard<std::mutex> locker(m_serverOption->mtx);
    m_serverOption->whiteList.clear();
    m_serverOption->port.clear();
    m_serverOption->address.clear();
  }
  return StopHttpServer();
}

void SoapServer::AddRoute(const std::string &reqName, const PkType &respType, HandleFunc func) {
  m_router->AddRoute(reqName, respType, func);
}

void SoapServer::SetWhiteList(const std::vector<std::string> &whiteList) {
  std::lock_guard<std::mutex> locker(m_serverOption->mtx);
  if (!whiteList.empty()) {
    m_serverOption->whiteList = whiteList;
  } else {
    m_serverOption->whiteList = {"0.0.0.0"};
  }
}

void SoapServer::InitRoute() {}

//初始化消息代理，指定格式转化器(编解码)
void SoapServer::InitMessageProxy() {
  auto messageProxy =
      std::make_shared<SoapMessageProxy>(std::make_shared<StringConverter>(m_soapTemplateMgr.GetOutputTemplate()),
                                         std::make_shared<SoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate()));
  m_router->InitMessageProxy(messageProxy);
}

bool SoapServer::StartHttpServer() {
  m_http_server = std::make_unique<cinatra::http_server>(m_processThreadNum);
  m_http_server->set_http_handler<cinatra::http_method::GET, cinatra::http_method::POST>(
      m_serverOption->address,
      [this](const cinatra::request &req, cinatra::response &res) mutable {
        res.add_header("Content-Type", "text/xml; charset=utf-8");
        std::string result;
        if (m_router->HandleRequest(req.body(), result)) {
          res.set_status_and_content(cinatra::status_type::ok, std::move(result));
          return;
        }

        res.set_status_and_content(cinatra::status_type::bad_request, "bad request");
      },
      AccessController{m_serverOption});
  // wsdl文件
  m_wsdlAddress = "SUService";
  auto serviceNamePos = m_serverOption->address.find_last_of('/');
  if (serviceNamePos != std::string::npos) m_wsdlAddress = m_serverOption->address.substr(serviceNamePos + 1);
  m_wsdlAddress = m_serverOption->address + '/' + m_wsdlAddress + ".wsdl";

  m_http_server->set_http_handler<cinatra::http_method::GET, cinatra::http_method::POST>(
      m_wsdlAddress, [this](const cinatra::request &req, cinatra::response &res) mutable {
        res.set_status_and_content(cinatra::status_type::ok, std::move(GetWsdlContent()));
      });

  //禁止访问静态资源
  m_http_server->set_download_check([this](cinatra::request &req, cinatra::response &res) {
    Error("bnorth: unauthorized access to 0.0.0.0:/{}", req.get_res_path());
    return false;
  });

  std::string errResult;

  if (!m_http_server->listen("0.0.0.0", std::string_view(m_serverOption->port.c_str(), m_serverOption->port.length()),
                             errResult)) {
    Error("bnorth: server listen at 0.0.0.0:{} failed: {}", m_serverOption->port + m_serverOption->address, errResult);
    return false;
  }
  Info("bnorth: server listen at 0.0.0.0:{} success", m_serverOption->port + m_serverOption->address);
  std::thread listenThread(&SoapServer::RunHttpServer, this);
  if (!m_runFlag && m_listenThread.joinable()) m_listenThread.join();
  m_listenThread.swap(listenThread);

  return true;
}

bool SoapServer::StopHttpServer() {
  if (m_http_server) m_http_server->stop();
  if (m_listenThread.joinable()) m_listenThread.join();
  return true;
}

void SoapServer::RunHttpServer() {
  pthread_setname_np(pthread_self(), "b_webservice");
  m_runFlag = true;
  m_http_server->run();
  // run为阻塞函数，退出时表示服务停止
  Info("bnorth: webservice server exit");
  m_runFlag = false;
}

std::string SoapServer::GetWsdlContent() {
  std::ifstream fileStream(m_soapTemplateMgr.GetWsdlPath());
  if (!fileStream) {
    return "";
  }
  std::stringstream buffer;
  buffer << fileStream.rdbuf();
  fileStream.close();
  return buffer.str();
}

bool SoapServer::AccessController::before(cinatra::request &req, cinatra::response &resp) {
  auto conn = req.get_conn<cinatra::NonSSL>();
  auto sourceIP = conn->remote_ip_port().first;
  bool addressable;
  {
    std::lock_guard<std::mutex> locker(m_serverOption->mtx);
    addressable = IPInWhiteList(sourceIP, m_serverOption->whiteList);
  }
  if (addressable) return true;
  Error("bnorth: intercept IP: {}, code: IP_OUTOFACL_ERROR", sourceIP);
  resp.set_status_and_content(cinatra::status_type::forbidden, "IP_OUTOFACL_ERROR");
  return false;
}

}  // namespace xboard
}  // namespace xbrother