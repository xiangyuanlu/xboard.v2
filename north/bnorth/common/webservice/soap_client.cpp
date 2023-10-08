#include "soap_client.h"

#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

SoapClient::SoapClient(const std::shared_ptr<SoapMessageProxy>& messageProxy, int defaultTimeout)
    : m_messageProxy(messageProxy), m_defaultTimeout(defaultTimeout) {
  m_http_client = cinatra::client_factory::instance().new_client();
  m_http_client->add_header("Content-Type", "text/xml");
  m_http_client->add_header("SOAPAction", "");
}

SoapClient::~SoapClient() { m_http_client->close(); }

void SoapClient::UpdateMessageProxy(const std::shared_ptr<SoapMessageProxy>& messageProxy) {
  std::lock_guard<std::shared_mutex> locker(m_mtx);
  m_messageProxy = messageProxy;
}

bool SoapClient::SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& soapResp) {
  return SendRequest(target, req, soapResp, m_defaultTimeout);
}

// soapmessage的发包和回包，失败了也会给status赋值
bool SoapClient::SendRequest(const std::string& target, const SoapMessage& req, SoapResponse& soapResp,
                             size_t timeOut) {
  std::string reqContent;
  {
    std::shared_lock<std::shared_mutex> locker(m_mtx);
    reqContent = m_messageProxy->Encode(req, MessageDefine::Request);
  }
  OpDebug("bnorth: SUClient send message:{}\n", reqContent);
  auto resp = m_http_client->post(target, reqContent, cinatra::req_content_type::none, timeOut);
  OpDebug("bnorth: SUClient receive message:{}\n", std::string(resp.resp_body.data(), resp.resp_body.size()));
  soapResp.status = resp.status;
  soapResp.respBody = resp.resp_body;

  if (resp.status != SoapStatusCode::ok) return false;

  SoapMessage respMessage;
  if (!m_messageProxy->Decode(resp.resp_body, respMessage)) {
    soapResp.status = SoapStatusCode::decode_error;
    return false;
  }
  soapResp.userData = respMessage.GetUserData();
  return true;
}

bool SoapClient::SendRequest(const std::string& target, const SoapMessage& req,
                             const std::shared_ptr<IStringConverter>& strCvt, SoapResponse& resp,
                             const std::shared_ptr<ISoapMessageConverter>& messageCvt) {
  return SendRequest(target, req, strCvt, resp, messageCvt, m_defaultTimeout);
}

bool SoapClient::SendRequest(const std::string& target, const SoapMessage& req,
                             const std::shared_ptr<IStringConverter>& strCvt, SoapResponse& soapResp,
                             const std::shared_ptr<ISoapMessageConverter>& messageCvt, size_t timeOut) {
  std::string reqContent = strCvt->ToSoapString(req, MessageDefine::Request);
  OpDebug("bnorth: SUClient send request message:{}\n", reqContent);
  auto resp = m_http_client->post(target, reqContent, cinatra::req_content_type::none, timeOut);
  OpDebug("bnorth: SUClient receive message:{}\n", std::string(resp.resp_body.data(), resp.resp_body.size()));
  soapResp.status = resp.status;
  soapResp.respBody = resp.resp_body;
  if (resp.status != SoapStatusCode::ok) return false;

  SoapMessage respMessage;
  if (!messageCvt->ToSoapMessage(resp.resp_body, respMessage)) {
    soapResp.status = SoapStatusCode::decode_error;
    return false;
  }
  soapResp.userData = respMessage.GetUserData();
  return true;
}

bool SoapClient::SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback) {
  return SendRequest(target, req, reqCallback, m_defaultTimeout);
}

//无论是否流程完整都会调用reqCallback将收发包写回(包错误时为空),返回值表示流程完全
bool SoapClient::SendRequest(const std::string& target, const SoapMessage& req, RequestCallback reqCallback,
                             size_t timeOut) {
  if (!reqCallback) return false;
  std::string reqContent, reqOut;
  {
    std::shared_lock<std::shared_mutex> locker(m_mtx);
    reqContent = m_messageProxy->Encode(req, MessageDefine::Request, reqOut);
  }
  OpDebug("bnorth: SUClient send request message:{}\n", reqContent);
  auto resp = m_http_client->post(target, reqContent, cinatra::req_content_type::none, timeOut);
  OpDebug("bnorth: SUClient receive message:{}\n", std::string(resp.resp_body.data(), resp.resp_body.size()));
  std::string respOut;
  if (resp.status != SoapStatusCode::ok) {
    respOut = resp.resp_body.empty() ? target + " no response, status " + std::to_string(resp.status)
                                     : std::string(resp.resp_body.data(), resp.resp_body.size());
    reqCallback(reqOut, respOut);
    return false;
  }

  if (m_messageProxy->Decode(resp.resp_body, respOut)) {
    reqCallback(reqOut, respOut);
    return true;
  }
  respOut = resp.resp_body.empty()
                ? target + " no response"
                : target + " response error\n" + std::string(resp.resp_body.data(), resp.resp_body.size());
  reqCallback(reqOut, respOut);
  return false;
}

}  // namespace xboard
}  // namespace xbrother