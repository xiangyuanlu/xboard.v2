#include "HNEP_client.h"

#include "HNEP_context.h"
#include "HNEP_define.h"
#include "HNEP_util.h"
#include "pkg/util/log/log.h"
#include "pkg/util/md5/md5.h"
#include "pkg/util/system/system.h"
#include "src/common_util.h"
#include "webservice/soap_util.h"

namespace xbrother {
namespace xboard {

void HNEPClient::Init(HNEPContext* context) {
  m_context = context;
  //创建客户端目录
  if (access(m_fileHome.c_str(), F_OK) != F_OK) {
    std::string cmd = "mkdir -p " + m_fileHome;
    system(cmd.c_str());
  }

  InitMessageProxy();
}

//获取状态的文字描述
std::string HNEPClient::GetStatusDescription(BClientState clientState) {
  if (clientState < BClientState::Serving) {
    return "未注册";
  } else if (clientState < BClientState::BadServer) {
    return "通信正常";
  } else if (clientState < BClientState::Destroyed) {
    return "通信异常";
  }
  //暂时都用未注册
  // return "未知状态";
  return "未注册";
}

void HNEPClient::InitMessageProxy() {
  //发送的包带时间戳和签名,回复的包不要求带时间戳和签名
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_shared<hnep_util::HNEPStringConverter>(m_soapTemplateMgr.GetInputTemplate(), ""),
      std::make_shared<SoapMessageConverter>(m_soapTemplateMgr.GetOutputTemplate()));
  m_clientFactory.UpdateMessageProxy(messageProxy);
}

bool HNEPClient::UpdateOption(const nlohmann::json& sourceJson) {
  m_name = sourceJson["name"];

  auto SC_IPIt = sourceJson.find(HNEPDefine::SC_IP);
  auto SC_portIt = sourceJson.find(HNEPDefine::SC_PORT);
  auto SC_AddressIt = sourceJson.find(HNEPDefine::SC_ADDRESS);
  auto registerNameIt = sourceJson.find(HNEPDefine::REGISTER_NAME);
  auto registerPasswordIt = sourceJson.find(HNEPDefine::REGISTER_PASSWORD);

  if (SC_IPIt == sourceJson.end() || SC_portIt == sourceJson.end() || SC_AddressIt == sourceJson.end() ||
      registerNameIt == sourceJson.end() || registerPasswordIt == sourceJson.end()) {
    return false;
  }

  bool restartFlag = false;
  // m_SCConf中任意一个参数有更改，则重启
  if (m_SCConf.IP != *SC_IPIt || m_SCConf.port != *SC_portIt || m_SCConf.address != *SC_AddressIt ||
      m_SCConf.name != *registerNameIt || m_SCConf.password != *registerPasswordIt) {
    restartFlag = true;
    m_SCConf.IP = *SC_IPIt;
    m_SCConf.port = *SC_portIt;
    m_SCConf.address = *SC_AddressIt;
    m_SCConf.URL = "http://" + m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;
    m_SCConf.name = *registerNameIt;
    m_SCConf.password = *registerPasswordIt;
  }

  auto SC_inputTemplateIt = sourceJson.find(HNEPDefine::SC_INPUT_TEMPLATE);
  auto SC_outputTemplateIt = sourceJson.find(HNEPDefine::SC_OUTPUT_TEMPLATE);
  //如果报文模板参数都为空，就用默认报文模板
  if (SC_inputTemplateIt == sourceJson.end() || SC_outputTemplateIt == sourceJson.end()) {
    if (!m_soapTemplateMgr.UpdateTemplate(SCDefaultInputTemplate, SCDefaultOutputTemplate)) return false;
  } else {
    if (!m_soapTemplateMgr.UpdateTemplate(*SC_inputTemplateIt, *SC_outputTemplateIt)) return false;
  }
  if (restartFlag) Start();
  return true;
}

bool HNEPClient::GetOption(nlohmann::json& result, bool includeTemplate) {
  bool updateFlag = false;
  // SC参数
  auto ipIt = result.find(HNEPDefine::SC_IP);
  auto portIt = result.find(HNEPDefine::SC_PORT);
  auto addressIt = result.find(HNEPDefine::SC_ADDRESS);
  if (ipIt == result.end() || portIt == result.end() || addressIt == result.end() ||
      m_SCConf.IP != std::string(*ipIt) || m_SCConf.port != std::string(*portIt) ||
      m_SCConf.address != std::string(*addressIt)) {
    result[HNEPDefine::SC_IP] = m_SCConf.IP;
    result[HNEPDefine::SC_PORT] = m_SCConf.port;
    result[HNEPDefine::SC_ADDRESS] = m_SCConf.address;
    updateFlag = true;
  }
  //报文模板
  if (includeTemplate && result.find(HNEPDefine::SC_INPUT_TEMPLATE) == result.end()) {
    //只会解析一次wsdl,因此有SC_INPUT_TEMPLATE等字段时就是最新的,不需要更新
    std::string inTemp, outTemp;
    m_soapTemplateMgr.GetSourceTemplate(inTemp, outTemp);
    result[HNEPDefine::SC_INPUT_TEMPLATE] = inTemp;
    result[HNEPDefine::SC_OUTPUT_TEMPLATE] = outTemp;
    updateFlag = true;
  }
  return updateFlag;
}

void HNEPClient::Start() {
  if (m_runFlag) Stop();
  std::thread th(&HNEPClient::Run, this);
  m_processThread.swap(th);
  Info("bnorth: SUClient {} start business success", m_SCConf.name);
}

void HNEPClient::Stop() {
  m_runFlag = false;
  m_clientState = BClientState::Destroyed;
  m_reloginVar.notify_all();
  m_runVar.notify_all();
  if (m_processThread.joinable()) m_processThread.join();
  m_clientFactory.Clear();
  Info("bnorth: SUClient {} stop business thread success", m_SCConf.name);
}

//停止并释放资源
void HNEPClient::Release() {
  if (m_runFlag) Stop();
  //直接删除整个目录(验证目录防止误删)
  const std::string& northHome = m_context->cfg->commonConf.BNorthHome;
  // /xbrother/app/xtemplate/norths/HNEPBNorth/xxxID/
  auto homeStrSize = northHome.size();
  if (homeStrSize > m_fileHome.size() || m_fileHome.substr(0, homeStrSize) != northHome) {
    Error("bnorth: dangerous file directory {} to delete, skip it", m_fileHome);
  } else {
    auto cmd = "rm -r " + m_fileHome;
    if (system(cmd.c_str()) == 0) Info("bnorth: delete directory {} success", m_fileHome);
  }
}

/**
 * @brief 向SC注册机发送报文
 *
 * @param req
 * @param resp 成员status是可信的
 * @return 见ResponseType Success表示完全成功
 */
ResponseType HNEPClient::SendToSCRegister(const SoapMessage& req, SoapResponse& resp) {
  if (m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
    CommonACKInfo ackInfo;
    resp.userData->GetObject(ackInfo);
    //尚未登录也视同通信中断
    // TODO:细分通信中断原因
    if (ackInfo.FailureCause == HNEPDefine::NOT_LOGIN_TEXT) {
      OnRequestFailed();
      return ResponseType::ServerFailure;
    }
    OnRequestSuccess();
    if (ackInfo.Result == EnumResult::SUCCESS) return ResponseType::Success;

    Error("bnorth: SUClient {} {} {} failed, FailureCause:{}", m_SCConf.name, req.GetPkType().Name, m_SCConf.URL,
          ackInfo.FailureCause);
    return ResponseType::DataFailure;
  } else {
    OnRequestFailed();
    Error("bnorth: SUClient {} {} {} failed, http status:{}", m_SCConf.name, req.GetPkType().Name, m_SCConf.URL,
          resp.status);
  }
  return ResponseType::ServerFailure;
}

ResponseType HNEPClient::SendToSCWorker(const SoapMessage& req, SoapResponse& resp) {
  if (m_clientState == BClientState::Disabled) {
    //避免服务不可用产生大量日志
    return ResponseType::ServerFailure;
  } else if (m_clientState < BClientState::Serving) {
    //不允许在注册之前上报工作报文
    //如果发生该调用，属于编码逻辑错误
    Error("bnorth: SUClient {} try {} to {} before LOGIN", m_SCConf.name, req.GetPkType().Name, m_SCConf.URL);
    return ResponseType::ServerFailure;
  }

  return SendToSCRegister(req, resp);
}

bool HNEPClient::CommandLog(const std::string& reqArgs, std::string& result) {
  nlohmann::json reqJson = nlohmann::json::parse(reqArgs);
  auto pkTypeIt = reqJson.find("PK_Type");
  auto argsIt = reqJson.find("args");
  if (pkTypeIt == reqJson.end() || argsIt == reqJson.end()) {
    result = "报文类型或参数缺失";
    return false;
  }
  auto reqMsg = CreateRequestMsg(*pkTypeIt, *argsIt);
  auto sendCallback = [&result](const std::string& req, const std::string& resp) {
    result = RebuildXML(req) + RebuildXML(resp);
  };
  m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, reqMsg, sendCallback);
  return true;
}

bool HNEPClient::UploadAlarms(std::vector<std::shared_ptr<TAlarm>> alarms) {
  auto toSendSize = alarms.size();
  UploadAlarmInfo reqInfo;
  reqInfo.SUID = m_context->cfg->localInfoConf.SUID;
  for (auto alarmPtr : alarms) {
    reqInfo.Values.TAlarmList.push_back(*alarmPtr);
  }

  SoapMessage req({HNEPPkType::SEND_ALARM, ""}, std::make_shared<UserData>(reqInfo));
  SoapResponse resp;
  auto sendResult = SendToSCWorker(req, resp);
  switch (sendResult) {
    case ResponseType::Success:
      Info("bnorth: {} upload {} alarms to {} success", m_SCConf.name, toSendSize, m_SCConf.URL);
      return true;
    case ResponseType::ServerFailure:
      for (auto& alarmPtr : alarms) {
        MarkAlarmDisconnected(alarmPtr->localID);
      }
      return false;
    default:
      break;
  }
  return true;
}

bool HNEPClient::ReUploadAlarm(std::vector<std::shared_ptr<TAlarm>> alarms) {
  UploadAlarmInfo reqInfo;
  reqInfo.SUID = m_context->cfg->localInfoConf.SUID;
  auto& sentAlarmList = reqInfo.Values.TAlarmList;
  for (auto alarmPtr : alarms) {
    //重传的告警,需要检查自己是否有标识过，防止推送其他客户端堆积的告警
    if (AlarmReserved(alarmPtr->localID)) sentAlarmList.push_back(*alarmPtr);
  }

  //没有需要重传的告警,直接返回
  if (sentAlarmList.empty()) {
    OnFailedAlarmChecked(alarms.size());
    return true;
  }

  SoapMessage req({HNEPPkType::SEND_ALARM, ""}, std::make_shared<UserData>(reqInfo));
  SoapResponse resp;
  auto sendResult = SendToSCWorker(req, resp);
  //重传失败的告警，不需要再标记
  switch (sendResult) {
    case ResponseType::Success:
      Info("bnorth: {} re-upload {} alarms to {} success", m_SCConf.name, sentAlarmList.size(), m_SCConf.URL);
      break;
    case ResponseType::ServerFailure:
      return false;
    default:
      break;
  }
  //只要不是通信异常，都不再重传
  for (auto& alarmInfo : sentAlarmList) MarkAlarmNoUsed(alarmInfo.localID);
  //偏移指针移动到下一个位置
  OnFailedAlarmChecked(alarms.size());

  return true;
}

bool HNEPClient::SendDevConfData(const SendDevConfDataInfo& reqInfo) {
  SoapMessage req({HNEPPkType::SEND_DEV_CONF_DATA, ""}, std::make_shared<UserData>(reqInfo));
  SoapResponse resp;
  if (ResponseType::Success == SendToSCRegister(req, resp)) {
    Info("bnorth: {} send {} device config to {} success", m_SCConf.name, reqInfo.Values.devices.size(), m_SCConf.URL);
    return true;
  }
  return false;
}

void HNEPClient::GetLoginInfo(std::string& userName, std::string& password) {
  userName = m_SCConf.name;
  password = m_SCConf.password;
}

// 注册和其他持续业务
void HNEPClient::Run() {
  //起一个线程名字
  std::string thName = "hnepclient_" + m_SCConf.name.substr(0, 4);
  pthread_setname_np(pthread_self(), thName.c_str());

  m_runFlag = true;
  m_clientState = BClientState::Init;
  //登录
  if (!Login()) {
    m_clientState = BClientState::Disabled;
    Error("bnorth: SUClient {} may not be available until update config and LOGIN", m_SCConf.name);
    return;
  }
  Info("bnorth: SUClient {} work on {}", m_SCConf.name, m_SCConf.URL);

  //启动其他持续业务

  //断线重连
  WaitReconnect();
}

bool HNEPClient::Login() {
  m_clientState = BClientState::Registering;
  LoginInfo loginInfo;
  loginInfo.SUID = m_context->cfg->localInfoConf.SUID;
  loginInfo.SUIP = m_context->cfg->localInfoConf.SUIP;
  loginInfo.SUMAC = m_context->cfg->localInfoConf.SUMAC;
  loginInfo.SUVER = m_context->cfg->localInfoConf.SUVER;
  loginInfo.PassWord = MD5(m_SCConf.password).toStr();
  loginInfo.UserName = m_SCConf.name;
  SoapMessage req({HNEPPkType::LOGIN, ""}, std::make_shared<UserData>(loginInfo));

  Info("bnorth: SUClient {} LOGIN {} ......", m_SCConf.name, m_SCConf.URL);
  int loginTryCount = 1;
  while (m_runFlag && BClientState::Registering == m_clientState) {
    SoapResponse resp;
    if (m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
      EmptyACKInfo ackInfo;
      resp.userData->GetObject(ackInfo);
      //为我方湖南电力B接口做特殊配置(这个FailureCause应该是成功回包才对！)
      if (ackInfo.Result == EnumResult::SUCCESS || ackInfo.FailureCause == "already login, repeated action") {
        Info("bnorth: SUClient {} LOGIN {} SUCCESS", m_SCConf.name, m_SCConf.URL);
        //重新登录时，不管是否是第一次登录，上报一次设备信息
        SendDevConfData();
        UploadFailedAlarms();
        //由于SC并不会拒绝时序错乱的告警，必须上报成功之后再更改客户端状态，避免时序问题
        m_clientState = BClientState::Serving;
        return true;
      }
      Error("bnorth: SUClient {} LOGIN {} failed, FailureCause:{}", m_SCConf.name, m_SCConf.URL, ackInfo.FailureCause);
      return false;
    }
    Error("bnorth: SUClient {} LOGIN {} failed, http status:{}", m_SCConf.name, m_SCConf.URL, resp.status);
    loginTryCount++;
    //防止注册过程中服务被停止
    if (!m_runFlag || BClientState::Registering != m_clientState) {
      Info("bnorth: SUClient {} stop and exit LOGIN", m_SCConf.name);
      break;
    }
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(m_context->cfg->debugConf.registerCycle));
    //提前被唤醒，将直接退出
  }
  return BClientState::Serving == m_clientState;
}

//自动断线重连(重新登录)
void HNEPClient::WaitReconnect() {
  while (m_runFlag) {
    if (BClientState::Serving != m_clientState) {
      Info("bnorth: SUClient {} try re-login {}...", m_SCConf.name, m_SCConf.URL);
      if (Login()) {
        m_clientState = BClientState::Serving;
        m_reconnectCallback();
      } else {
        m_clientState = BClientState::Disabled;
      }
    }
    if (!m_runFlag) break;
    //休眠直到下一次重新登录
    //由于登录不上的原因很多，不应该被提前唤醒，否则容易无限登录
    std::unique_lock<std::mutex> lock(m_reloginMtx);
    m_reloginVar.wait_for(lock, std::chrono::seconds(m_context->cfg->debugConf.registerCycle));
  }
}

//一次性上报所有堆积的失败告警
// PS:用于处理登录前产生的告警
void HNEPClient::UploadFailedAlarms() {
  auto failedAlarms = m_context->clientMgr->GetFailedAlarms(GetFailedPos());
  if (!failedAlarms.empty()) Info("bnorth: upload alarms which were accumulated before LOGIN");
  while (!failedAlarms.empty()) {
    if (!UploadAlarms(failedAlarms)) return;
    //只要不是通信异常，都不再重传
    for (auto& alarmInfo : failedAlarms) MarkAlarmNoUsed(alarmInfo->localID);
    //偏移指针移动到下一个位置
    OnFailedAlarmChecked(failedAlarms.size());
    failedAlarms = m_context->clientMgr->GetFailedAlarms(GetFailedPos());
  }
}

//主动上报所有设备配置数据
void HNEPClient::SendDevConfData() {
  SendDevConfDataInfo reqInfo;
  reqInfo.SUID = m_context->cfg->localInfoConf.SUID;
  m_context->resourceMgr->GetAllResource(reqInfo);
  SendDevConfData(reqInfo);
}

void HNEPClient::OnRequestSuccess() {
  if (BClientState::Disabled == m_clientState) return;
  m_failedRequestCount = 0;
  if (BClientState::Registering != m_clientState) m_clientState = BClientState::Serving;
}

void HNEPClient::OnRequestFailed() {
  if (BClientState::Disabled == m_clientState) return;
  if (m_failedRequestCount < 5) m_failedRequestCount++;
  if (m_failedRequestCount > 3) m_clientState = BClientState::BadServer;
}

//传入报文类型和参数,创建一个请求消息(调试用)
SoapMessage HNEPClient::CreateRequestMsg(const std::string& pkType, const nlohmann::json& args) {
  if (pkType == HNEPPkType::LOGIN) {
    LoginInfo reqInfo(args);
    return SoapMessage({pkType, ""}, std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::SEND_ALARM) {
    UploadAlarmInfo reqInfo;
    reqInfo.SUID = args["SUID"];
    TAlarm alarm(args);
    reqInfo.Values.TAlarmList.emplace_back(alarm);
    return SoapMessage({pkType, ""}, std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::SEND_DEV_CONF_DATA) {
    SendDevConfDataInfo reqInfo;
    reqInfo.SUID = args["SUID"];
    TSignal tSignal(args);
    TDevConf tDevConf(args);
    tDevConf.Signals.Signals.emplace_back(tSignal);
    tDevConf.Signals.Count = 1;
    reqInfo.Values.devices.emplace_back(tDevConf);
    return SoapMessage({pkType, ""}, std::make_shared<UserData>(reqInfo, 2, ' '));
  }
  return SoapMessage();
}

}  // namespace xboard
}  // namespace xbrother
