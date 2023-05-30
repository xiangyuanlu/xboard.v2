#include "CTC_client.h"

#include "CTC_center.h"
#include "CTC_define.h"
#include "CTC_message.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {
using namespace ctc;

void CTCClient::InitMessageProxy() {
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_shared<SafetyStringConverter>(soapTemplateMgr.GetInputTemplate(), m_registerConf.password),
      std::make_shared<SafetySoapMessageConverter>(soapTemplateMgr.GetOutputTemplate(), m_registerConf.password));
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
  auto address = std::string(sourceJson[CTCDefine::SC_ADDRESS]);
  if (address != m_SCConf.address) m_SCConf.address = address;

  bool restartFlag = false;
  std::string registerURL =
      "http://" + std::string(*registerIPIt) + ":" + std::string(*registerPortIt) + m_SCConf.address;
  if (m_registerConf.URL != registerURL || m_registerConf.name != *registerNameIt ||
      m_registerConf.password != *registerPasswordIt) {
    restartFlag = true;
    m_registerConf.URL = registerURL;
    m_registerConf.name = *registerNameIt;
    m_registerConf.password = *registerPasswordIt;
  }

  //也从页面配置加载采集机信息，以便调试时不需要注册就能上报
  auto SC_IP = std::string(sourceJson[CTCDefine::SC_IP]);
  auto SC_port = std::string(sourceJson[CTCDefine::SC_PORT]);
  if (!SC_IP.empty() || !SC_port.empty()) {
    m_SCConf.IP = SC_IP;
    m_SCConf.port = SC_port;
    m_SCConf.URL = "http://" + m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;
  }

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
  if (!CheckLogin() && !Login()) {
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
  loginInfo.Password = m_registerConf.password;
  loginInfo.SUModel = ctcConfig->localInfoConf.hardwareModel;
  loginInfo.SUHardVer = ctcConfig->localInfoConf.hardwareVersion;
  loginInfo.SUVendor = ctcConfig->localInfoConf.manufacturer;
  loginInfo.SUSoftVer = ctcConfig->localInfoConf.softwareVersion;

  SoapMessage req({"LOGIN", "101"}, std::make_shared<UserData>(loginInfo));
  //注册的回包可能没有时间戳和签名
  const auto& strCvt = m_clientFactory.GetMessageProxy()->GetStringConverter();
  auto msgCvt = std::make_shared<SoapMessageConverter>(soapTemplateMgr.GetOutputTemplate());
  while (m_runFlag) {
    SoapResponse resp;
    if (soapClient->SendRequest(m_registerConf.URL, req, strCvt, resp, msgCvt)) {
      LoginACKInfo ackInfo;
      resp.userData->GetObject(ackInfo);
      if (ackInfo.Result == CTCDefine::RESULT_SUCCESS) {
        //注册成功，结束
        m_SCConf.IP = ackInfo.SCIP;
        m_SCConf.port = ackInfo.SCPort;
        m_SCConf.URL = "http://" + m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;
        Info("bnorth: LOGIN SUCCESS, SC_IP:{}, SC_Port:{}", m_SCConf.IP, m_SCConf.port);
        return true;
      } else {
        //注册失败:TODO:视情况继续注册或结束
        Error("bnorth: Login {} Failed, FailureCode:{}, FailureCause:{}", m_registerConf.URL, ackInfo.FailureCode,
              ackInfo.FailureCause);
      }
    }
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(ctcConfig->debugConf.registerCycle));
    //提前被唤醒，将直接退出
  }
  return false;
}

bool CTCClient::CheckLogin() {
  SUIDInfo reqInfo;
  reqInfo.SUID = CTCCenter::GetInstance().GetCTCConfig()->localInfoConf.SUID;
  SoapMessage req({"SUREADY", "103"}, std::make_shared<UserData>(reqInfo));
  const auto& soapClient = m_clientFactory.GetClient();
  SoapResponse resp;
  if (!soapClient->SendRequest(m_registerConf.URL, req, resp)) {
    return false;
  }
  CommonACKInfo ackInfo;
  resp.userData->GetObject(ackInfo);
  if (ackInfo.Result != CTCDefine::RESULT_SUCCESS) {
    Error("bnorth: CheckLogin on {} result: {}, FailureCode:{}, FailureCause:{}", m_registerConf.URL,
          ackInfo.FailureCode, ackInfo.FailureCause);
    return false;
  }
  return true;
}

bool CTCClient::UploadAlarm(const EventInfo& eventInfo) {
  //

  CommonAlarmInfo<TAlarmList> respInfo;
  TAlarmInfo alarm;
  int index = eventInfo.ruleId.find("-");
  std::string deviceID = eventInfo.ruleId.substr(0, index);  //第三方的设备id
  std::string spid = eventInfo.ruleId.substr(index + 1);     //第三方的设备id
  alarm.SUID = CTCCenter::GetInstance().GetCTCConfig()->localInfoConf.SUID;
  alarm.SerialNo = eventInfo.number;
  alarm.DeviceID = deviceID;
  alarm.SPID = spid;
  alarm.AlarmDesc = eventInfo.description;
  alarm.StartTime = xbrother::util::GetLocalTime(eventInfo.state.createtime);
  alarm.EndTime = xbrother::util::GetLocalTime(eventInfo.state.recovetime);
  alarm.AlarmLevel = EnumAlarmLevel(eventInfo.level);
  alarm.AlarmFlag = eventInfo.state.status == Status::Born ? EnumFlag::BEGIN : EnumFlag::END;
  alarm.TriggerVal = atof(eventInfo.state.snapshot.c_str());
  respInfo.Values.TAlarmList.push_back(alarm);

  SoapMessage req({"SEND_ALARM", "601"}, std::make_shared<UserData>(respInfo));

  //注册的回包可能没有时间戳和签名
  const auto& strCvt = m_clientFactory.GetMessageProxy()->GetStringConverter();
  auto msgCvt = std::make_shared<SoapMessageConverter>(soapTemplateMgr.GetOutputTemplate());
  const auto& soapClient = m_clientFactory.GetClient();

  SoapResponse resp;
  if (soapClient->SendRequest(m_registerConf.URL, req, strCvt, resp, msgCvt)) {
    UploadAlarmACKInfo ackInfo;
    resp.userData->GetObject(ackInfo);
    if (ackInfo.Result == CTCDefine::RESULT_SUCCESS) {
      //告警上报成功
      Info("bnorth: SEND_ALARM SUCCESS");
      return true;
    } else {
      //告警上报失败
      Error("bnorth: UploadAlarm {} Failed, FailureCode:{}, FailureCause:{}", m_registerConf.URL, ackInfo.FailureCode,
            ackInfo.FailureCause);
    }
    if (!ackInfo.FailureSerialNo.empty()) {
    }
  }

  return true;
}

}  // namespace xboard
}  // namespace xbrother
