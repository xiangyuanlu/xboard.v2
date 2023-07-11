#include "HNEP_client.h"

#include "HNEP_center.h"
#include "HNEP_define.h"
#include "alarm/b_alarm_mgr.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {
using namespace hnep;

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
      std::make_shared<SafetyStringConverter>(m_soapTemplateMgr.GetInputTemplate(), m_registerConf.password),
      std::make_shared<SoapMessageConverter>(m_soapTemplateMgr.GetOutputTemplate()));
  m_clientFactory.UpdateMessageProxy(messageProxy);
}

bool HNEPClient::SCUpdateOption(const nlohmann::json& sourceJson) {
  auto registerIPIt = sourceJson.find(HNEPDefine::REGISTER_IP);
  if (registerIPIt == sourceJson.end() || *registerIPIt != m_registerConf.IP) return false;

  auto SC_IPIt = sourceJson.find(HNEPDefine::SC_IP);
  auto SC_portIt = sourceJson.find(HNEPDefine::SC_PORT);
  if (SC_IPIt != sourceJson.end() && SC_portIt != sourceJson.end()) {
    m_SCConf.IP = *SC_IPIt;
    m_SCConf.port = *SC_portIt;
    if (!m_SCConf.IP.empty()) {
      m_SCConf.URL = "http://" + m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;
      Info("bnorth: SUClient {} receive SC_IP:{}, port:{} from {}", m_registerConf.name, m_SCConf.IP, m_SCConf.port,
           m_registerConf.IP);
      if (m_clientState != BClientState::Serving) {
        m_clientState = BClientState::Serving;

        m_runVar.notify_all();
        m_clientFactory.Clear();

        Info("bnorth: SUClient {} restart serving on SCServer {}", m_registerConf.name, m_SCConf.URL);
      }
      m_reconnectCallback();
      return true;
    }
  }
  return false;
}

bool HNEPClient::UpdateOption(const nlohmann::json& sourceJson) {
  m_name = sourceJson["name"];
  //注册信息

  auto registerIPIt = sourceJson.find(HNEPDefine::REGISTER_IP);
  auto registerPortIt = sourceJson.find(HNEPDefine::REGISTER_PORT);
  auto registerNameIt = sourceJson.find(HNEPDefine::REGISTER_NAME);
  auto registerPasswordIt = sourceJson.find(HNEPDefine::REGISTER_PASSWORD);
  if (registerIPIt == sourceJson.end() || registerPortIt == sourceJson.end() || registerNameIt == sourceJson.end() ||
      registerPasswordIt == sourceJson.end()) {
    return false;
  }

  // SC注册机路径和采集机路径用同一个
  auto address = std::string(sourceJson[HNEPDefine::SC_ADDRESS]);
  if (address != m_SCConf.address) m_SCConf.address = address;

  bool restartFlag = false;
  bool initFlag = m_registerConf.IP.empty();
  std::string registerURL =
      "http://" + std::string(*registerIPIt) + ":" + std::string(*registerPortIt) + m_SCConf.address;
  if (m_registerConf.IP != *registerIPIt || m_registerConf.URL != registerURL ||
      m_registerConf.name != *registerNameIt || m_registerConf.password != *registerPasswordIt) {
    restartFlag = true;
    m_registerConf.IP = *registerIPIt;
    m_registerConf.URL = registerURL;
    m_registerConf.name = *registerNameIt;
    m_registerConf.password = *registerPasswordIt;
  }

  //也从页面配置加载采集机信息，避免每次重启时重新向SC注册
  if (m_SCConf.IP.empty()) {
    auto SC_IPIt = sourceJson.find(HNEPDefine::SC_IP);
    auto SC_portIt = sourceJson.find(HNEPDefine::SC_PORT);
    if (SC_IPIt != sourceJson.end() && SC_portIt != sourceJson.end()) {
      m_SCConf.IP = *SC_IPIt;
      m_SCConf.port = *SC_portIt;
      if (!m_SCConf.IP.empty()) m_SCConf.URL = "http://" + m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;
    }
  } else if (restartFlag && !initFlag) {
    //如果注册信息有更新且不是初始化，重置采集机信息
    m_SCConf.IP.clear();
    m_SCConf.port.clear();
    m_SCConf.URL.clear();
  }

  auto SC_inputTemplateIt = sourceJson.find(HNEPDefine::SC_INPUT_TEMPLATE);
  auto SC_outputTemplateIt = sourceJson.find(HNEPDefine::SC_OUTPUT_TEMPLATE);
  //如果报文模板参数都为空，就用wsdl解析报文模板
  if (SC_inputTemplateIt == sourceJson.end() || SC_outputTemplateIt == sourceJson.end()) {
    if (!m_soapTemplateMgr.UpdateFromWSDL()) return false;
  } else {
    if (!m_soapTemplateMgr.UpdateTemplate(*SC_inputTemplateIt, *SC_outputTemplateIt)) return false;
  }
  if (restartFlag) Start();
  return true;
}

//获取动态参数
bool HNEPClient::GetOption(nlohmann::json& result, bool includeTemplate) {
  bool updateFlag = false;
  //采集机参数
  auto ipIt = result.find(HNEPDefine::SC_IP);
  auto portIt = result.find(HNEPDefine::SC_PORT);
  if (ipIt == result.end() || portIt == result.end() || m_SCConf.IP != std::string(*ipIt) ||
      m_SCConf.port != std::string(*portIt)) {
    result[HNEPDefine::SC_IP] = m_SCConf.IP;
    result[HNEPDefine::SC_PORT] = m_SCConf.port;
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
  Info("bnorth: SUClient {} start business success", m_registerConf.name);
}

void HNEPClient::Stop() {
  m_runFlag = false;
  m_clientState = BClientState::Destroyed;
  m_runVar.notify_all();
  if (m_processThread.joinable()) m_processThread.join();
  m_clientFactory.Clear();
  Info("bnorth: SUClient {} stop business success", m_registerConf.name);
}

//停止并释放资源
void HNEPClient::Release() {
  if (m_runFlag) Stop();
  //直接删除整个目录(验证目录防止误删)
  const std::string& northHome = HNEPCenter::GetInstance().GetHNEPConfig()->commonConf.BNorthHome;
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
  if (m_clientFactory.GetClient(m_registerConf.URL)->SendRequest(m_registerConf.URL, req, resp)) {
    CommonACKInfo ackInfo;
    resp.userData->GetObject(ackInfo);
    if (ackInfo.Result == EnumResult::SUCCESS || ackInfo.Result == EnumResult::SUCCESS_CODE)
      return ResponseType::Success;

    Error("bnorth: SUClient {} {} {} failed, FailureCode:{}, FailureCause:{}", m_registerConf.name,
          req.GetPkType().Name, m_registerConf.URL, ackInfo.FailureCode, ackInfo.FailureCause);
    return ResponseType::DataFailure;
  } else {
    Error("bnorth: SUClient {} {} {} failed, http status:{}", m_registerConf.name, req.GetPkType().Name,
          m_registerConf.URL, resp.status);
  }
  return ResponseType::ServerFailure;
}

//往SC采集机发报文(PS:建议在调用前提前检查CheckSCWorkerAvailable，避免源结构体转化后才发现不可用 浪费性能)
ResponseType HNEPClient::SendToSCWorker(const SoapMessage& req, SoapResponse& resp) {
  // if (!CheckSCWorkerAvailable()) {
  //   Error("bnorth: SUClient {} {} failed because SC service not available", m_registerConf.name,
  //   req.GetPkType().Name); return ResponseType::ServerFailure;
  // }

  if (m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
    CommonACKInfo ackInfo;
    resp.userData->GetObject(ackInfo);
    if (ackInfo.Result == EnumResult::SUCCESS || ackInfo.Result == EnumResult::SUCCESS_CODE)
      return ResponseType::Success;

    Error("bnorth: SUClient {} {} {} failed, FailureCode:{}, FailureCause:{}", m_registerConf.name,
          req.GetPkType().Name, m_SCConf.URL, ackInfo.FailureCode, ackInfo.FailureCause);
    return ResponseType::DataFailure;
  } else {
    Error("bnorth: SUClient {} {} {} failed, http status:{}", m_registerConf.name, req.GetPkType().Name, m_SCConf.URL,
          resp.status);
  }
  return ResponseType::ServerFailure;
}

bool HNEPClient::CommandLog(const std::string& reqArgs, std::string& result) {
  nlohmann::json reqJson = nlohmann::json::parse(reqArgs);
  auto pkTypeIt = reqJson.find("PK_Type");
  auto argsIt = reqJson.find("args");
  if (pkTypeIt == reqJson.end() || argsIt == reqJson.end()) {
    result = "报文类型或参数缺失";
    return false;
  }
  std::string targetURL;
  if (*pkTypeIt == HNEPPkType::LOGIN || *pkTypeIt == HNEPPkType::SUREADY) {
    targetURL = m_registerConf.URL;
  } else {
    if (!CheckSCWorkerAvailable()) {
      result = "无法建立与SC采集机的通信";
      return false;
    }
    targetURL = m_SCConf.URL;
  }
  auto reqMsg = CreateRequestMsg(*pkTypeIt, *argsIt);
  auto sendCallback = [&result](const std::string& req, const std::string& resp) {
    rapidxml::xml_document<> doc;
    auto reqCopy = req;
    doc.parse<0>(&reqCopy.front());
    std::string reqStr;
    rapidxml::print(std::back_inserter(reqStr), doc, 0);
    result = reqStr + resp;
  };
  m_clientFactory.GetClient(targetURL)->SendRequest(targetURL, reqMsg, sendCallback);
  return true;
}

//一般情况下,如果已经注册,不需要重新注册
// IP地址变更时,需要重新注册
void HNEPClient::Run() {
  //起一个线程名字
  std::string thName = "hnepclient_" + m_registerConf.name.substr(0, 4);
  pthread_setname_np(pthread_self(), thName.c_str());

  m_runFlag = true;
  m_clientState = BClientState::Init;
  if (!CheckLogin() && !Login()) {
    m_clientState = BClientState::Unknown;
    Info("bnorth: SUClient {} exit Login", m_registerConf.name);
    return;
  }
  Info("bnorth: SUClient {} work on SC_IP:{}, SC_Port:{}", m_registerConf.name, m_SCConf.IP, m_SCConf.port);
  m_clientState = BClientState::Serving;

  //启动其他持续业务

  //心跳 PS：阻塞

  Heartbeat();
}

bool HNEPClient::Login() {
  m_clientState = BClientState::Registering;
  const auto& hnepConfig = HNEPCenter::GetInstance().GetHNEPConfig();
  LoginInfo loginInfo;
  loginInfo.SUID = hnepConfig->localInfoConf.SUID;
  loginInfo.SUIP = hnepConfig->localInfoConf.SUIP;
  loginInfo.SUPort = hnepConfig->serverOption->port;
  loginInfo.UserName = m_registerConf.name;
  loginInfo.Password = m_registerConf.password;
  loginInfo.SUModel = hnepConfig->localInfoConf.hardwareModel;
  loginInfo.SUHardVer = hnepConfig->localInfoConf.hardwareVersion;
  loginInfo.SUVendor = hnepConfig->localInfoConf.manufacturer;
  loginInfo.SUSoftVer = hnepConfig->localInfoConf.softwareVersion;
  SoapMessage req({HNEPPkType::LOGIN, HNEPPkType::LOGIN_CODE}, std::make_shared<UserData>(loginInfo));

  Info("bnorth: SUClient {} LOGIN {} ......", m_registerConf.name, m_registerConf.URL);
  while (m_runFlag && BClientState::Registering == m_clientState) {
    SoapResponse resp;
    if (ResponseType::Success == SendToSCRegister(req, resp)) {
      LoginACKInfo ackInfo;
      resp.userData->GetObject(ackInfo);
      m_SCConf.IP = ackInfo.SCIP;
      m_SCConf.port = ackInfo.SCPort;
      m_SCConf.URL = "http://" + m_SCConf.IP + ":" + m_SCConf.port + m_SCConf.address;
      HNEPCenter::GetInstance().SetWhiteList(ackInfo.ACL);
      Info("bnorth: SUClient {} LOGIN {} SUCCESS", m_registerConf.name, m_registerConf.URL);
      return true;
    }
    //防止注册过程中服务被停止
    if (!m_runFlag || BClientState::Registering != m_clientState) {
      Info("bnorth: SUClient {} stop and exit LOGIN", m_registerConf.name);
      break;
    }
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(hnepConfig->debugConf.registerCycle));
    //提前被唤醒，将直接退出
  }
  return BClientState::Serving == m_clientState;
}

bool HNEPClient::CheckLogin() {
  //如果正确配置,本来是不需要验证采集机URL的
  //为了防止多个B接口配置同一个SC作为注册机,先验证
  if (m_SCConf.URL.empty()) return false;
  SUIDInfo reqInfo;
  reqInfo.SUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.SUID;
  SoapMessage req({HNEPPkType::SUREADY, HNEPPkType::SUREADY_CODE}, std::make_shared<UserData>(reqInfo));
  SoapResponse resp;
  if (ResponseType::Success == SendToSCRegister(req, resp)) {
    Info("bnorth: SUClient {} already login {}", m_registerConf.name, m_registerConf.URL);
    return true;
  }
  return false;
}

//检查SC采集机/工作机服务是否可用
bool HNEPClient::CheckSCWorkerAvailable() { return BClientState::Serving == m_clientState && !m_SCConf.URL.empty(); }

//持续发送SUREADY作为心跳
void HNEPClient::Heartbeat() {
  if (!m_runFlag) return;
  //等待一轮心跳周期，开始心跳
  {
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock,
                      std::chrono::seconds(HNEPCenter::GetInstance().GetHNEPConfig()->heartbeatConf.regularCycle));
  }
  /* 每次心跳最多重试perRetryTimes，均失败时才心跳失败
     累积心跳失败次数达到failureThreshold时，心跳变速
     客户端停止服务时，停止心跳  */
  const auto& heartbeatConf = HNEPCenter::GetInstance().GetHNEPConfig()->heartbeatConf;
  Info("bnorth: SUClient {} heartbeat begin", m_registerConf.name);
  int failedCount = 0;
  while (m_runFlag) {
    PkType reqPKType{HNEPPkType::SUREADY, HNEPPkType::SUREADY_CODE};
    SUIDInfo reqInfo;
    reqInfo.SUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.SUID;
    SoapMessage req(reqPKType, std::make_shared<UserData>(reqInfo));
    SoapResponse resp;
    if (ResponseType::Success == SendToSCRegister(req, resp)) {
      //复位
      m_clientState = BClientState::Serving;
      failedCount = 0;
      m_reconnectCallback();
    } else {
      bool retrySuccess = false;
      //失败之后再至多尝试retryTimes次
      for (int i = 1; m_runFlag && i < heartbeatConf.perRetryTimes; i++) {
        //重新读取SUID防止被更新
        reqInfo.SUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.SUID;
        SoapMessage reRequest(reqPKType, std::make_shared<UserData>(reqInfo));
        retrySuccess = ResponseType::Success == SendToSCRegister(reRequest, resp);
        if (retrySuccess) break;
      }
      if (retrySuccess) {
        //复位
        m_clientState = BClientState::Serving;
        failedCount = 0;
        m_reconnectCallback();
      } else {
        failedCount++;
        if (failedCount >= heartbeatConf.failureThreshold) {
          //通信异常，暂用BadServer即可
          m_clientState = BClientState::BadServer;
          Error("bnorth: SUClient {} heartbeat failed, count {}", m_registerConf.name, failedCount);
        }
      }
    }
    if (!m_runFlag) break;

    //下一次心跳时间
    int nextHeartbeat =
        BClientState::Serving == m_clientState ? heartbeatConf.regularCycle : heartbeatConf.disconnectedCycle;
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::seconds(nextHeartbeat));
  }
  Info("bnorth: SUClient {} heartbeat end", m_registerConf.name);
}

//正常告警上报
bool HNEPClient::UploadAlarm(std::shared_ptr<TAlarmInfo>& alarmInfo) {
  if (!CheckSCWorkerAvailable()) {
    Error("bnorth: SUClient {} UploadAlarm SerialNo:{} failed as SC service not available", m_registerConf.name,
          alarmInfo->SerialNo);
    MarkAlarmDisconnected(alarmInfo->SerialNo);
    OnSentFailed();
    return false;
  }
  CommonAlarmInfo<TAlarmList> reqInfo;
  reqInfo.Values.TAlarmList.push_back(*alarmInfo);
  SoapMessage req({HNEPPkType::SEND_ALARM, HNEPPkType::SEND_ALARM_CODE}, std::make_shared<UserData>(reqInfo));
  SoapResponse resp;
  auto sendResult = SendToSCWorker(req, resp);
  switch (sendResult) {
    case ResponseType::Success:
      OnSentSuccess();
      Info("bnorth: {} Device_ID:{}, SPID:{} SEND_ALARM SUCCESS", m_registerConf.name, alarmInfo->DeviceID,
           alarmInfo->SPID);
      return true;
    case ResponseType::ServerFailure:
      MarkAlarmDisconnected(alarmInfo->SerialNo);
      OnSentFailed();
      return false;
    case ResponseType::DataFailure:
      MarkAlarmRefused(alarmInfo->SerialNo);
      OnSentRefused();
      return false;
    default:
      break;
  }
  return false;
}

//重传告警上报,这里不使用引用参数，否则可能有线程安全问题
//所有重传告警需要手动标识;只要不是通信异常，需要累积失败队列中的偏移量
bool HNEPClient::ReUploadAlarm(std::vector<std::shared_ptr<TAlarmInfo>> alarmInfos) {
  auto toSendSize = alarmInfos.size();
  if (!CheckSCWorkerAvailable()) {
    //重传告警不需要重复标识通信异常
    Error("bnorth: SUClient {} try re-upload {} alarm failed as SC service not available", m_registerConf.name,
          toSendSize);
    OnSentFailed();
    return false;
  }
  CommonAlarmInfo<TAlarmList> reqInfo;
  for (auto alarmPtr : alarmInfos) {
    //重传的告警,需要检查自己是否有标识过
    if (AlarmReserved(alarmPtr->SerialNo)) reqInfo.Values.TAlarmList.push_back(*alarmPtr);
  }
  //没有需要重传的告警,直接返回
  if (reqInfo.Values.TAlarmList.empty()) {
    OnFailedAlarmChecked(toSendSize);
    return true;
  }
  auto sentAlarmSize = reqInfo.Values.TAlarmList.size();
  if (sentAlarmSize > 1) {
    Info("bnorth: SUClient {} re-upload {} alarm...", m_registerConf.name, sentAlarmSize);
  } else {
    Info("bnorth: SUClient {} re-upload alarm {}...", m_registerConf.name, reqInfo.Values.TAlarmList.front().SerialNo);
  }

  SoapMessage req({HNEPPkType::SEND_ALARM, HNEPPkType::SEND_ALARM_CODE}, std::make_shared<UserData>(reqInfo));
  SoapResponse resp;

  if (m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
    OnFailedAlarmChecked(toSendSize);
    UploadAlarmACKInfo ackInfo;
    resp.userData->GetObject(ackInfo);
    if (ackInfo.Result == EnumResult::SUCCESS || ackInfo.Result == EnumResult::SUCCESS_CODE) {
      OnSentSuccess();
      Info("bnorth: {} re-upload {} alarms success", m_registerConf.name, sentAlarmSize);
      for (auto& alarmInfo : reqInfo.Values.TAlarmList) {
        MarkAlarmNoUsed(alarmInfo.SerialNo);
      }
      return true;
    }

    resp.userData->GetObject(ackInfo);
    if (!ackInfo.FailureSerialNo.empty()) {
      OnSentRefused();
      for (auto& failedSerialNo : ackInfo.FailureSerialNo) {
        if (!MarkAlarmRefused(failedSerialNo))
          Warn("bnorth: alarm {} failed attempts exceeds 3, no longer re-upload", failedSerialNo);
      }
    }
  } else {
    OnSentFailed();
    Error("bnorth: SUClient {} re-upload {} alarms to {} failed, http status:{}", m_registerConf.name, sentAlarmSize,
          m_SCConf.URL, resp.status);
  }
  return false;
}

bool HNEPClient::AskSchemeconfig() {
  if (!CheckSCWorkerAvailable()) {
    Error("bnorth: SC service not available when {}", __FUNCTION__);
    return false;
  }
  SUIDInfo reqInfo;
  reqInfo.SUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.SUID;
  SoapMessage req({HNEPPkType::ASK_SCHEMECONFIG, HNEPPkType::ASK_SCHEMECONFIG_CODE},
                  std::make_shared<UserData>(reqInfo));

  SoapResponse resp;
  if (!m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
    return false;
  }
  CommonACKInfo ackInfo;
  resp.userData->GetObject(ackInfo);

  Info("bnorth: AskSchemeconfig on {} result: {}, FailureCode:{}, FailureCause:{}", m_SCConf.URL, ackInfo.Result,
       ackInfo.FailureCode, ackInfo.FailureCause);
  if (ackInfo.Result != EnumResult::SUCCESS) {
    return false;
  }
  return true;
}

bool HNEPClient::AskFactotyConfig() {
  if (!CheckSCWorkerAvailable()) {
    Error("bnorth: SC service not available when {}", __FUNCTION__);
    return false;
  }
  SUIDInfo reqInfo;
  reqInfo.SUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.SUID;
  SoapMessage req({HNEPPkType::ASK_FACTORYCONFIG, HNEPPkType::ASK_FACTORYCONFIG_CODE},
                  std::make_shared<UserData>(reqInfo));

  SoapResponse resp;
  if (!m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
    return false;
  }
  CommonACKInfo ackInfo;
  resp.userData->GetObject(ackInfo);

  Info("bnorth: AskFactotyConfig on {} result: {}, FailureCode:{}, FailureCause:{}", m_SCConf.URL, ackInfo.Result,
       ackInfo.FailureCode, ackInfo.FailureCause);
  if (ackInfo.Result != EnumResult::SUCCESS) {
    return false;
  }
  return true;
}

bool HNEPClient::SendFactotyConfig() {
  if (!CheckSCWorkerAvailable()) {
    Error("bnorth: SC service not available when {}", __FUNCTION__);
    return false;
  }
  std::vector<std::string> vecFiles;
  HNEPCenter::GetInstance().GetFactoryConfig(vecFiles);
  FactoryConfigInfo reqInfo;
  reqInfo.SUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.SUID;
  SoapMessage req({HNEPPkType::ASK_FACTORYCONFIG, HNEPPkType::ASK_FACTORYCONFIG_CODE},
                  std::make_shared<UserData>(reqInfo));

  SoapResponse resp;
  if (!m_clientFactory.GetClient(m_SCConf.URL)->SendRequest(m_SCConf.URL, req, resp)) {
    return false;
  }
  CommonACKInfo ackInfo;
  resp.userData->GetObject(ackInfo);

  Info("bnorth: SendFactotyConfig on {} result: {}, FailureCode:{}, FailureCause:{}", m_SCConf.URL, ackInfo.Result,
       ackInfo.FailureCode, ackInfo.FailureCause);
  if (ackInfo.Result != EnumResult::SUCCESS) {
    return false;
  }
  return true;
}

//传入报文类型和参数,创建一个请求消息(调试用)
SoapMessage HNEPClient::CreateRequestMsg(const std::string& pkType, const nlohmann::json& args) {
  if (pkType == HNEPPkType::LOGIN) {
    LoginInfo reqInfo(args);
    return SoapMessage({HNEPPkType::LOGIN, HNEPPkType::LOGIN_CODE}, std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::SUREADY) {
    SUIDInfo reqInfo(args);
    return SoapMessage({HNEPPkType::SUREADY, HNEPPkType::SUREADY_CODE}, std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::ASK_SCHEMECONFIG) {
    SUIDInfo reqInfo(args);
    return SoapMessage({HNEPPkType::ASK_SCHEMECONFIG, HNEPPkType::ASK_SCHEMECONFIG_CODE},
                       std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::ASK_FACTORYCONFIG) {
    SUIDInfo reqInfo(args);
    return SoapMessage({HNEPPkType::ASK_FACTORYCONFIG, HNEPPkType::ASK_FACTORYCONFIG_CODE},
                       std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::SEND_FACTORYCONFIG) {
    FactoryConfigInfo reqInfo(args);
    return SoapMessage({HNEPPkType::SEND_FACTORYCONFIG, HNEPPkType::SEND_FACTORYCONFIG_CODE},
                       std::make_shared<UserData>(reqInfo, 2, ' '));
  } else if (pkType == HNEPPkType::SEND_ALARM) {
    // args":{"SerialNo":"45466575254","SUID":"44-45-53-54-00-00","DeviceID":"","SPID":"0_1_1","StartTime":"2023-06-03T10:50:14.000Z",
    // "EndTime":"2023-06-03T10:50:17.000Z","TriggerVal":"10","AlarmLevel":"1","AlarmFlag":"1","AlarmDesc":"线电压Uab过高（420V）"}}
    CommonAlarmInfo<TAlarmList> reqInfo;
    TAlarmInfo alarm;
    alarm.SUID = args["SUID"];
    alarm.SPID = args["SPID"];
    alarm.SerialNo = args["SerialNo"];
    alarm.DeviceID = args["DeviceID"];
    alarm.AlarmDesc = args["AlarmDesc"];
    alarm.AlarmFlag = EnumFlag(atoi(args["AlarmFlag"].get<std::string>().c_str()));
    alarm.AlarmLevel = EnumAlarmLevel(atoi(args["AlarmLevel"].get<std::string>().c_str()));
    alarm.StartTime = args["StartTime"];
    alarm.EndTime = args["EndTime"];
    alarm.TriggerVal = atoi(args["TriggerVal"].get<std::string>().c_str());
    reqInfo.Values.TAlarmList.push_back(alarm);
    return SoapMessage({HNEPPkType::SEND_ALARM, HNEPPkType::SEND_ALARM_CODE},
                       std::make_shared<UserData>(reqInfo, 2, ' '));
  }
  return SoapMessage();
}

}  // namespace xboard
}  // namespace xbrother
