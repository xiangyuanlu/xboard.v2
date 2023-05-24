#include "CTC_client.h"

#include "CTC_center.h"
#include "CTC_define.h"
#include "CTC_message.h"

namespace xbrother {
namespace xboard {
using namespace ctc;

void CTCClient::InitMessageProxy() {
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_unique<SafetyStringConverter>(soapTemplateMgr.GetInputTemplate(), m_registerConf.password),
      std::make_unique<SafetySoapMessageConverter>(soapTemplateMgr.GetOutputTemplate(), m_registerConf.password));
  m_clientFactory.UpdateMessageProxy(messageProxy);
}

bool CTCClient::UpdateOption(const nlohmann::json& sourceJson) {
  //注册信息

  auto registerIPIt = sourceJson.find(CTCDefine::REGISTER_IP);
  auto registerPortIt = sourceJson.find(CTCDefine::REGISTER_PORT);
  auto registerNameIt = sourceJson.find(CTCDefine::REGISTER_NAME);
  auto registerPasswordIt = sourceJson.find(CTCDefine::REGISTER_PASSWORD);
  if (registerIPIt == sourceJson.end() || registerPortIt == sourceJson.end() || registerNameIt == sourceJson.end() ||
      registerPasswordIt == sourceJson.end()) {
    return false;
  }
  // SC注册机路径和采集机路径用同一个
  auto SC_addressIt = sourceJson.find(CTCDefine::SC_ADDRESS);
  if (registerIPIt != sourceJson.end()) m_SCConf.address = *SC_addressIt;

  bool restartFlag = false;
  std::string registerURL =
      "http://" + std::string(*registerIPIt) + ":" + std::string(*registerPortIt) + m_SCConf.address;
  if (m_registerConf.URL != registerURL || m_registerConf.name != *registerIPIt ||
      m_registerConf.password != *registerIPIt) {
    restartFlag = true;
    m_registerConf.URL = registerURL;
    m_registerConf.name = *registerIPIt;
    m_registerConf.password = *registerIPIt;
  }

  //不从页面配置加载采集机信息

  // auto SC_IPIt = sourceJson.find(CTCDefine::SC_IP);
  // auto SC_portIt = sourceJson.find(CTCDefine::SC_PORT);

  auto SC_inputTemplateIt = sourceJson.find(CTCDefine::SC_INPUT_TEMPLATE);
  auto SC_outputTemplateIt = sourceJson.find(CTCDefine::SC_OUTPUT_TEMPLATE);
  //如果报文模板参数都为空，就用wsdl解析报文模板
  if (SC_inputTemplateIt == sourceJson.end() || SC_outputTemplateIt == sourceJson.end()) {
    if (!soapTemplateMgr.UpdateFromWSDL()) return false;
    // TODO设置解析结果回调
    // PS：在这个情况下是第一次创建
  } else {
    if (!soapTemplateMgr.UpdateTemplate(*SC_inputTemplateIt, *SC_outputTemplateIt)) return false;
  }
  if (restartFlag) Start();
  return true;
}

void CTCClient::Start() {
  if (m_runFlag) Stop();
  std::thread th(&CTCClient::Run, this);
  m_processThread.swap(th);
}

void CTCClient::Stop() {
  m_runVar.notify_all();
  if (m_processThread.joinable()) m_processThread.join();
}

void CTCClient::Run() {
  if (!Login()) {
    m_clientState = BClientState::Destroyed;
    return;
  }
  m_clientState = BClientState::Serving;
  //其他持续业务
}

bool CTCClient::Login() {
  m_clientState = BClientState::Registering;
  const auto& soapClient = m_clientFactory.GetClient();
  const auto& ctcConfig = CTCCenter::GetInstance().GetCTCConfig();
  LoginInfo loginInfo;
  loginInfo.SUID = ctcConfig->localInfoConf.SUID;
  loginInfo.SUIP = ctcConfig->localInfoConf.SUIP;
  loginInfo.SUPort = ctcConfig->runtimeServerConf->port;
  loginInfo.UserName = m_registerConf.name;
  loginInfo.PassWord = m_registerConf.password;
  loginInfo.SUHardVer = ctcConfig->localInfoConf.hardwareVersion;
  loginInfo.SUVendor = ctcConfig->localInfoConf.hardwareModel;
  loginInfo.SUSoftVer = ctcConfig->localInfoConf.softwareVersion;

  SoapMessage req({"Login", "101"}, std::make_shared<UserData>(loginInfo));
  while (m_runFlag) {
    SoapResponse resp;
    if (soapClient->SendRequest(m_registerConf.URL, req, resp)) {
      //注册成功，结束
      LoginACKInfo ackInfo;
      resp.userData->GetObject(ackInfo);
      m_SCConf.IP = ackInfo.SCIP;
      m_SCConf.port = ackInfo.SCPort;
      m_SCConf.URL = m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;

      return true;
    }
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(60));
    //提前被唤醒，将直接退出
  }
  return false;
}

}  // namespace xboard
}  // namespace xbrother
