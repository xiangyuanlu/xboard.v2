#include "CTCC_server.h"

#include "CTCC_center.h"
#include "CTCC_context.h"
#include "CTCC_message.h"
#include "CTCC_util.h"
#include "ctcc_resource/CTCC_container.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/system/system.h"

namespace xbrother {
namespace xboard {

CTCCServer::CTCCServer(int threadNum, const std::string& wsdlPath)
    : SoapServer(threadNum, wsdlPath), m_context(nullptr) {}

void CTCCServer::Init(CTCCContext* context) {
  m_context = context;
  SoapServer::Init(m_context->cfg->serverOption);
}

//更新服务端运行时配置：报文模板、端口、路径、白名单
//有需要时自动重启服务
//返回更新是否成功
bool CTCCServer::UpdateOption(const nlohmann::json& sourceJson) {
  //完全信任前端配置的内容
  bool updateFlag = false;
  //模板配置
  auto SU_inputTemplateIt = sourceJson.find(CTCCDefine::SU_INPUT_TEMPLATE);
  auto SU_outputTemplateIt = sourceJson.find(CTCCDefine::SU_OUTPUT_TEMPLATE);

  //如果报文模板参数都为空，就用wsdl解析报文模板
  if (SU_inputTemplateIt == sourceJson.end() || SU_outputTemplateIt == sourceJson.end()) {
    updateFlag = true;
  } else {
    // TODO：提高比较效率
    if (m_serverOption->inputTemplate != *SU_inputTemplateIt ||
        m_serverOption->outputTemplate != *SU_outputTemplateIt) {
      m_serverOption->inputTemplate = *SU_inputTemplateIt;
      m_serverOption->outputTemplate = *SU_outputTemplateIt;
      updateFlag = true;
    }
  }
  if (updateFlag && !Update()) return false;
  updateFlag = false;
  //服务配置
  auto port = std::string(sourceJson[CTCCDefine::SU_PORT]);
  auto address = std::string(sourceJson[CTCCDefine::SU_ADDRESS]);
  auto whiteList = std::string(sourceJson[CTCCDefine::WHITE_LIST]);
  if (port != m_serverOption->port || address != m_serverOption->address) {
    updateFlag = true;
  }
  m_serverOption->port = port;
  m_serverOption->address = address;
  //由于页面不能配置白名单，但重启后要重新读，故只尝试初始化
  if (!m_runFlag && m_serverOption->whiteList.empty()) {
    util::SplitString(whiteList, ";", m_serverOption->whiteList);
  }
  if (updateFlag && !Start()) return false;
  return true;
}

//动态参数回显
bool CTCCServer::GetOption(nlohmann::json& result) {
  bool updateFlag = false;
  //白名单
  auto currWhiteList = GetWhiteListString();
  if (std::string(result[CTCCDefine::WHITE_LIST]) != currWhiteList) {
    result[CTCCDefine::WHITE_LIST] = currWhiteList;
    updateFlag = true;
  }
  //报文模板
  if (result.find(CTCCDefine::SU_INPUT_TEMPLATE) == result.end()) {
    std::string inTemp, outTemp;
    m_soapTemplateMgr.GetSourceTemplate(inTemp, outTemp);
    result[CTCCDefine::SU_INPUT_TEMPLATE] = inTemp;
    result[CTCCDefine::SU_OUTPUT_TEMPLATE] = outTemp;
    updateFlag = true;
  }
  return updateFlag;
}

std::string CTCCServer::GetWhiteListString() {
  std::string result;
  for (const auto& filtIP : m_serverOption->whiteList) {
    result += filtIP;
    result += ';';
  }
  if (result.empty()) return "";
  result.pop_back();
  return result;
}

//消息拦截
// 1过滤非本系统的SUID
std::shared_ptr<UserData> CTCCServer::MessageFilter(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  const std::string& localSUID = m_context->cfg->localInfoConf.SUID;
  if (reqInfo.SUID != localSUID) {
    Error("bnorth: unknown SUID:{}, local: {}", reqInfo.SUID, localSUID);
    CommonACKInfo respInfo;
    respInfo.SUID = reqInfo.SUID;
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::SUID_ERROR;
    return std::make_shared<UserData>(respInfo);
  }

  return nullptr;
}

//设置过滤器,注册业务接口
void CTCCServer::InitRoute() {
  m_router->SetMessageFilter(std::bind(&CTCCServer::MessageFilter, this, std::placeholders::_1));

  m_router->AddRoute("SET_SCIP", {"SET_SCIP_ACK", "106"}, std::bind(&CTCCServer::SetSCIP, this, std::placeholders::_1));
  m_router->AddRoute("GET_SCHEMECONFIG", {"GET_SCHEMECONFIG_ACK", "204"},
                     std::bind(&CTCCServer::GetSchemeConfig, this, std::placeholders::_1));
  m_router->AddRoute("SET_SCHEMECONFIG", {"SET_SCHEMECONFIG_ACK", "206"},
                     std::bind(&CTCCServer::SetSchemeConfig, this, std::placeholders::_1));
  m_router->AddRoute("GET_FACTORYCONFIG", {"GET_FACTORYCONFIG_ACK", "306"},
                     std::bind(&CTCCServer::GetFactoryConfig, this, std::placeholders::_1));
  m_router->AddRoute("SET_FACTORYCONFIG", {"SET_FACTORYCONFIG_ACK", "308"},
                     std::bind(&CTCCServer::SetFactoryConfig, this, std::placeholders::_1));
  m_router->AddRoute("GET_SPCONFIGOPTION", {"GET_SPCONFIGOPTION_ACK", "402"},
                     std::bind(&CTCCServer::GetSPConfigOption, this, std::placeholders::_1));
  m_router->AddRoute("SET_SPCONFIGOPTION", {"SET_SPCONFIGOPTION_ACK", "404"},
                     std::bind(&CTCCServer::SetSPConfigOption, this, std::placeholders::_1));
  m_router->AddRoute("GET_DATA", {"GET_DATA_ACK", "502"}, std::bind(&CTCCServer::GetData, this, std::placeholders::_1));
  m_router->AddRoute("ASK_TODAYHISDATA", {"ASK_TODAYHISDATA_ACK", "504"},
                     std::bind(&CTCCServer::AskTodayHistory, this, std::placeholders::_1));
  m_router->AddRoute("GET_ACTIVEALARM", {"GET_ACTIVEALARM_ACK", "604"},
                     std::bind(&CTCCServer::GetActiveAlarm, this, std::placeholders::_1));
  m_router->AddRoute("SET_RMCTRLCMD", {"SET_RMCTRLCMD_ACK", "702"},
                     std::bind(&CTCCServer::SetRMCtrlCmd, this, std::placeholders::_1));
  m_router->AddRoute("GET_SUFTP", {"GET_SUFTP_ACK", "802"},
                     std::bind(&CTCCServer::GetSUFtp, this, std::placeholders::_1));
  m_router->AddRoute("SET_SUFTP", {"SET_SUFTP_ACK", "804"},
                     std::bind(&CTCCServer::SetSUFtp, this, std::placeholders::_1));
  m_router->AddRoute("SET_TIME", {"SET_TIME_ACK", "902"}, std::bind(&CTCCServer::SetTime, this, std::placeholders::_1));
  m_router->AddRoute("GET_SUINFO", {"GET_SUINFO_ACK", "1002"},
                     std::bind(&CTCCServer::GetSUInfo, this, std::placeholders::_1));
  m_router->AddRoute("SET_SUREBOOT", {"SET_SUREBOOT_ACK", "1102"},
                     std::bind(&CTCCServer::SetSUReboot, this, std::placeholders::_1));
  m_router->AddRoute("GET_SORESINFO", {"GET_SORESINFO_ACK", "1104"},
                     std::bind(&CTCCServer::GetSOResInfo, this, std::placeholders::_1));
  m_router->AddRoute("GET_SMARTDOOR", {"GET_SMARTDOOR_ACK", "1201"},
                     std::bind(&CTCCServer::GetSmartDoor, this, std::placeholders::_1));
  m_router->AddRoute("SET_SMARTDOOR", {"SET_SMARTDOOR_ACK", "1203"},
                     std::bind(&CTCCServer::SetSmartDoor, this, std::placeholders::_1));
  m_router->AddRoute("GET_SMARTDOORUSER", {"GET_SMARTDOORUSER_ACK", "1209"},
                     std::bind(&CTCCServer::GetSmartDoorUser, this, std::placeholders::_1));
}

void CTCCServer::InitMessageProxy() {
  std::shared_ptr<SoapMessageProxy> messageProxy;
  if (m_context->cfg->messageType.serverType == "None") {
    messageProxy = std::make_shared<SoapMessageProxy>(
        std::make_shared<StringConverter>(m_soapTemplateMgr.GetOutputTemplate()),
        std::make_shared<SoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate()));
  } else if (m_context->cfg->messageType.serverType == "Timestamps") {
    messageProxy = std::make_shared<SoapMessageProxy>(
        std::make_shared<TimeStampStringConverter>(m_soapTemplateMgr.GetOutputTemplate()),
        std::make_shared<TimestampSoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate(),
                                                        m_context->cfg->messageType.verifyTimestamp));
  } else if (m_context->cfg->messageType.serverType == "Sign") {
    messageProxy = std::make_shared<SoapMessageProxy>(
        std::make_shared<SignStringConverter>(m_soapTemplateMgr.GetOutputTemplate(),
                                              m_context->cfg->messageType.password),
        std::make_shared<SignSoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate(),
                                                   m_context->cfg->messageType.password,
                                                   m_context->cfg->messageType.verifySign));
  } else if (m_context->cfg->messageType.serverType == "All") {
    messageProxy = std::make_shared<SoapMessageProxy>(
        std::make_shared<AllStringConverter>(m_soapTemplateMgr.GetOutputTemplate(),
                                             m_context->cfg->messageType.password),
        std::make_shared<AllSoapMessageConverter>(
            m_soapTemplateMgr.GetInputTemplate(), m_context->cfg->messageType.password,
            m_context->cfg->messageType.verifyTimestamp, m_context->cfg->messageType.verifySign));
  } else {  //工具用到的
    messageProxy = std::make_shared<SoapMessageProxy>(
        std::make_unique<SafetyStringConverter>(m_soapTemplateMgr.GetOutputTemplate(), ""),
        std::make_unique<SafetySoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate(), "",
                                                     m_context->cfg->debugConf.varifySign));
  }
  m_router->InitMessageProxy(messageProxy);
}

std::shared_ptr<UserData> CTCCServer::SetSCIP(const std::shared_ptr<UserData>& req) {
  SetSCIPInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);

  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;

  if (reqInfo.SCLoginIP.empty() || reqInfo.SCIP.empty() || reqInfo.SCPort.empty()) {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::OTHER_ERROR;
    respInfo.FailureCause = "Necessary parameters missing";
    return std::make_shared<UserData>(respInfo);
  }

  nlohmann::json optionJson{{CTCCDefine::REGISTER_IP, reqInfo.SCLoginIP},
                            {CTCCDefine::SC_IP, reqInfo.SCIP},
                            {CTCCDefine::SC_PORT, reqInfo.SCPort}};
  bool updateSuccess = false;
  for (auto clientIt : m_context->clientMgr->GetAllClients()) {
    if (clientIt.second->SCUpdateOption(optionJson)) updateSuccess = true;
  }

  if (updateSuccess) {
    SetWhiteList(reqInfo.ACL);
    Info("bnorth: SetSCIP whiteList: {}", GetWhiteListString());
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::OTHER_ERROR;
    respInfo.FailureCause = "No such SU rigister in " + reqInfo.SCLoginIP;
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSchemeConfig(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;

  if (CTCCCenter::GetInstance().GetStdConfig2Ftp()) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSchemeConfig(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);
  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;

  if (CTCCCenter::GetInstance().SetStdConfigFromFtp()) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetFactoryConfig(const std::shared_ptr<UserData>& req) {
  //
  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  GetFactoryConfigACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;

  //
  std::vector<std::string> vecFiles;
  if (CTCCCenter::GetInstance().GetFactoryConfig(vecFiles)) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
  }

  for (auto& file : vecFiles) {
    // fileListInfo.push_back({file});
    respInfo.FileList.ConfigFile.push_back({file});
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetFactoryConfig(const std::shared_ptr<UserData>& req) {
  FactoryConfigInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);
  SetFactoryConfigACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.FailureCode = " ";
  respInfo.FailureCause = " ";

  std::vector<std::string> vecFiles;
  // for (auto& file : reqInfo.FileList.ConfigFile) {
  //   vecFiles.push_back(file.FileName);
  // }
  //

  if (CTCCCenter::GetInstance().SetFactoryConfig(vecFiles)) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
  }

  for (auto& file : vecFiles) {
    respInfo.FileList.SuccessFileList.ConfigFile.push_back({file});
  }

  auto userData = std::make_shared<UserData>(respInfo);
  Info("SetFactoryConfig data:{}", userData->Data());
  return userData;
  // return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSPConfigOption(const std::shared_ptr<UserData>& req) {
  GetDataInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.DeviceList.empty()) return nullptr;

  GetConfigOptionACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;
  //获取全部测点的情况
  if (ctcc_util::CheckThridDIDRefersALL(reqInfo.DeviceList.begin()->ID)) {
    m_context->resourceMgr->GetAllResource(respInfo);
  } else {
    for (const auto& deviceSpotID : reqInfo.DeviceList) {
      if (deviceSpotID.SPIDs.empty()) continue;
      bool getSuccess = ctcc_util::CheckSPIDRefersALL(*deviceSpotID.SPIDs.begin())
                            //获取指定设备全部测点的情况
                            ? m_context->resourceMgr->GetSpots(deviceSpotID.ID, respInfo)
                            //同时指定了设备和测点的情况
                            : m_context->resourceMgr->GetSpots(deviceSpotID.ID, deviceSpotID.SPIDs, respInfo);
      //这里失败一定是设备ID不存在
      if (getSuccess) {
        respInfo.Values.devices.back().ID = deviceSpotID.ID;
      } else {
        respInfo.FailureCode = EnmuFailure::DEVICEID_ERROR;
        respInfo.Result = EnumResult::FAILURE;
      }
    }
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSPConfigOption(const std::shared_ptr<UserData>& req) {
  SetConfigOptionInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);
  if (reqInfo.Values.devices.empty()) return nullptr;
  SetConfigOptionACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;

  for (auto& device : reqInfo.Values.devices) {
    DeviceSPIDsResult deviceList;
    deviceList.ID = device.ID;
    for (auto& spInfo : device.TConfigOption) {
      if (spInfo.OptionID > EnumConfigOption::FOUR || spInfo.OptionID < EnumConfigOption::ONE) {
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCause = EnmuFailure::STDCONFIG_ERROR;
        deviceList.FailList.emplace_back(spInfo.SPID);
        continue;
      }
      if (!m_context->resourceMgr->SetSpotStdOption(device.ID, spInfo.SPID, spInfo.OptionID)) {
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCause = EnmuFailure::SPID_ERROR;
        deviceList.FailList.emplace_back(spInfo.SPID);
        continue;
      }
      deviceList.SuccessList.emplace_back(spInfo.SPID);
    }
    respInfo.DeviceList.emplace_back(deviceList);
  }

  m_context->resourceMgr->SaveFile();
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetData(const std::shared_ptr<UserData>& req) {
  GetDataInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.DeviceList.empty()) return nullptr;

  /****test****/
  GetSORecouceInfo soInfo;
  /****test****/

  GetDataAckInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;
  //获取全部测点的情况
  if (ctcc_util::CheckThridDIDRefersALL(reqInfo.DeviceList.begin()->ID)) {
    m_context->resourceMgr->GetAllResource(respInfo);
    /****test****/
    m_context->resourceMgr->GetAllResource(soInfo);
    /****test****/
  } else {
    for (const auto& deviceSpotID : reqInfo.DeviceList) {
      /****test****/
      soInfo.DeviceList.push_back({deviceSpotID.ID});
      /****test****/
      if (deviceSpotID.SPIDs.empty()) continue;
      bool getSuccess = ctcc_util::CheckSPIDRefersALL(*deviceSpotID.SPIDs.begin())
                            //获取指定设备全部测点的情况
                            ? m_context->resourceMgr->GetSpots(deviceSpotID.ID, respInfo)
                            //同时指定了设备和测点的情况
                            : m_context->resourceMgr->GetSpots(deviceSpotID.ID, deviceSpotID.SPIDs, respInfo);
      //这里失败一定是设备ID不存在
      if (getSuccess) {
        respInfo.Values.devices.back().ID = deviceSpotID.ID;
      } else {
        respInfo.FailureCode = EnmuFailure::DEVICEID_ERROR;
        respInfo.Result = EnumResult::FAILURE;
      }
    }
  }

  /****test****/
  // GetSORecouceInfo soInfo;
  // soInfo.SUID = "CTZJ0123456";
  // SODeviceID deviceIDs;
  // deviceIDs.DeviceID = "1120001";
  // soInfo.DeviceList.push_back({"1120001"});
  // soInfo.DeviceList.push_back({"1120002"});
  auto soreq = std::make_shared<UserData>(soInfo, 2, ' ');
  GetSOResInfo(soreq);
  /****test****/

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::AskTodayHistory(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;

  CTCCCenter::GetInstance().GetHistoryDataFile();

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetActiveAlarm(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  CommonACKInfo<TAlarmList> respInfo;
  respInfo.Result = EnumResult::SUCCESS;

  ActiveMap mapActive;
  m_context->alarmMgr->GetAllActiveAlarm(mapActive);
  for (auto& valuePair : mapActive) {
    TAlarmInfo alarm;
    if (!ctcc_util::EventInfo2TAlarmInfo(valuePair.second, reqInfo.SUID, alarm)) continue;
    respInfo.Values.TAlarmList.emplace_back(alarm);
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetRMCtrlCmd(const std::shared_ptr<UserData>& req) {
  SetRMCtrlCmdInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);
  if (reqInfo.Values.devices.empty()) return nullptr;

  SetRMCtrlCmdACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;
  //每一组设备
  for (auto& deviceTSemaphores : reqInfo.Values.devices) {
    DeviceSPIDsResult deviceSpotResult;
    deviceSpotResult.ID = deviceTSemaphores.ID;
    //每一组设备下的测点
    for (auto& t_Semaphore : deviceTSemaphores.TSemaphores) {
      std::string errCause;
      //分测点类型转化为本地控制方法
      switch (t_Semaphore.Type) {
        //遥控,使用映射值
        case EnumType::DO: {
          DOContainer spotContainer;
          if (!m_context->resourceMgr->GetSpot(deviceTSemaphores.ID, t_Semaphore.SPID, spotContainer)) {
            errCause = EnmuFailure::SPID_ERROR;
            break;
          }
          if (spotContainer.GetEnumType() != EnumType::DO) {
            errCause = EnmuFailure::CTRL_PARA_ERROR;
            break;
          }
          CTCCCenter::GetInstance().Control(spotContainer.GetResourceID(),
                                            spotContainer.GetDOValue(t_Semaphore.MeasuredVal), errCause);
        } break;
        //遥调,使用值
        case EnumType::AO: {
          if (t_Semaphore.MeasuredVal.empty()) {
            errCause = EnmuFailure::CTRL_PARA_ERROR;
            break;
          }
          AOContainer spotContainer;
          if (!m_context->resourceMgr->GetSpot(deviceTSemaphores.ID, t_Semaphore.SPID, spotContainer)) {
            errCause = EnmuFailure::SPID_ERROR;
            break;
          }
          if (spotContainer.GetEnumType() != EnumType::AO) {
            errCause = EnmuFailure::CTRL_PARA_ERROR;
            break;
          }
          if (t_Semaphore.MeasuredVal == BNORTH_SPOTVALUE_DELETED || t_Semaphore.MeasuredVal == BNORTH_SPOTVALUE_INIT) {
            errCause = EnmuFailure::OTHER_ERROR;
            break;
          }
          //直接改t_Semaphore的
          if (t_Semaphore.Meanings == EnumDeviceMeanings::Increase) {
            auto realValue = std::stof(t_Semaphore.MeasuredVal) + std::stof(spotContainer.GetCurrentValue());
            t_Semaphore.MeasuredVal = std::to_string(realValue);
          } else if (t_Semaphore.Meanings == EnumDeviceMeanings::Decrease) {
            auto realValue = std::stof(spotContainer.GetCurrentValue()) - std::stof(t_Semaphore.MeasuredVal);
            t_Semaphore.MeasuredVal = std::to_string(realValue);
          } else if (t_Semaphore.Meanings != EnumDeviceMeanings::Assignment) {
            //非AO的Meanings
            errCause = EnmuFailure::CTRL_PARA_ERROR;
            break;
          }
          CTCCCenter::GetInstance().Control(spotContainer.GetResourceID(), t_Semaphore.MeasuredVal, errCause);
        } break;
        default:
          errCause = EnmuFailure::OTHER_ERROR;
          break;
      }
      //设置控制结果
      if (errCause.empty()) {
        deviceSpotResult.SuccessList.push_back(t_Semaphore.SPID);
      } else {
        deviceSpotResult.FailList.push_back(t_Semaphore.SPID);
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCode = errCause;
        respInfo.FailureCause += (t_Semaphore.SPID + ':' + errCause + ';');
      }
    }
    respInfo.deviceList.push_back(deviceSpotResult);
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSUFtp(const std::shared_ptr<UserData>& req) {
  if (!m_context->ftpServerMgr) {
    Error("bnorth Get ftp server error");
    return nullptr;
  }

  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  FTPACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;
  // 获取配置
  FTPConfig ftpCfg;
  m_context->ftpServerMgr->GetFTPInfo(ftpCfg);
  respInfo.UserName = ftpCfg.scUser.userName;
  respInfo.Password = ftpCfg.scUser.userPwd;
  respInfo.FTPPort = ftpCfg.port;

  /****test****/
  // GetSORecouceInfo soInfo;
  // soInfo.SUID = "CTZJ0123456";
  // SODeviceID deviceIDs;
  // deviceIDs.DeviceID = "1120001";
  // soInfo.DeviceList.push_back({"1120001"});
  // soInfo.DeviceList.push_back({"1120002"});
  // auto soreq = std::make_shared<UserData>(soInfo, 2, ' ');
  // GetSOResInfo(soreq);
  /****test****/

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSUFtp(const std::shared_ptr<UserData>& req) {
  if (!m_context->ftpServerMgr) {
    Error("bnorth Get ftp server error");
    return nullptr;
  }
  SetFTPInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);
  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  if (!reqInfo.FTPPort.empty() && !reqInfo.UserName.empty() && !reqInfo.Password.empty()) {
    //设在配置
    FTPConfig ftpCfg;
    m_context->ftpServerMgr->GetFTPInfo(ftpCfg);
    ftpCfg.scUser.userName = reqInfo.UserName;
    ftpCfg.scUser.userPwd = reqInfo.Password;
    ftpCfg.port = reqInfo.FTPPort;
    m_context->ftpServerMgr->SetFTPInfo(ftpCfg);
    respInfo.Result = EnumResult::SUCCESS;
    Info("bnorth  SetSUFtp  success");
  } else {
    respInfo.Result = EnumResult::FAILURE;
    Error("bnorth  SetSUFtp  error");
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetTime(const std::shared_ptr<UserData>& req) {
  SetTimeInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);

  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;

  if (reqInfo.Time.Year <= 1970 || reqInfo.Time.Month <= 0 || reqInfo.Time.Month > 12 || reqInfo.Time.Day <= 0 ||
      reqInfo.Time.Day > xbrother::util::GetDaysInMonth(reqInfo.Time.Year, reqInfo.Time.Month) ||
      reqInfo.Time.Hour < 0 || reqInfo.Time.Hour > 24 || reqInfo.Time.Minute < 0 || reqInfo.Time.Minute > 60 ||
      reqInfo.Time.Second < 0 || reqInfo.Time.Second > 60) {
    // respInfo.FailureCode = "";
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::DATA_FORMAT_ERROR;
    Error("bnorth: time format  error: year:{} ,month:{} ,day:{} ,hour:{} ,minute:{} ,second:{}", reqInfo.Time.Year,
          reqInfo.Time.Month, reqInfo.Time.Day, reqInfo.Time.Hour, reqInfo.Time.Minute, reqInfo.Time.Second);
  } else {
    xbrother::util::DateTime date;
    date.year = reqInfo.Time.Year;
    date.month = reqInfo.Time.Month;
    date.day = reqInfo.Time.Day;
    date.hour = reqInfo.Time.Hour;
    date.minute = reqInfo.Time.Minute;
    date.second = reqInfo.Time.Second;

    int ret = xbrother::util::SynClock(date);
    if (ret == 0) {
      respInfo.Result = EnumResult::SUCCESS;
      Info("bnorth: set system time success: year:{} ,month:{} ,day:{} ,hour:{} ,minute:{} ,second:{}",
           reqInfo.Time.Year, reqInfo.Time.Month, reqInfo.Time.Day, reqInfo.Time.Hour, reqInfo.Time.Minute,
           reqInfo.Time.Second);
    } else {
      respInfo.Result = EnumResult::FAILURE;
      Error("bnorth: system settime  error, try it with root access");
    }
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSUInfo(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  req->GetObject(reqInfo);
  StatusACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;

  auto clientSentStatus = m_context->clientMgr->GetClientsSentStatus();
  switch (clientSentStatus) {
    case SentStatus::ConnectError:
      respInfo.Result = EnumResult::FAILURE;
      respInfo.FailureCode = EnmuFailure::Alarm_Sending_Failed;
      break;
    case SentStatus::RefusedError:
      respInfo.Result = EnumResult::FAILURE;
      respInfo.FailureCode = EnmuFailure::Alarm_Failed;
      break;
    default:
      break;
  }

  std::stringstream cpuStream, memStream;
  cpuStream << std::fixed << std::setprecision(1) << xbrother::util::GetCpuUsageRatio();
  memStream << std::fixed << std::setprecision(1) << xbrother::util::GetMemoryUsageRatio1();
  respInfo.TSUStatus.CPUUsage = cpuStream.str();
  respInfo.TSUStatus.MEMUsage = memStream.str();
  respInfo.TSUStatus.SUDateTime = xbrother::util::GetLocalTime();

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSUReboot(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);

  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;

  Info("bnorth:SU Reboot Start");

  if (xbrother::util::Reboot() != 0) {
    respInfo.Result = EnumResult::FAILURE;
    Error("bnorth: reboot error");
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSOResInfo(const std::shared_ptr<UserData>& req) {
  GetSORecouceInfo reqInfo;
  req->GetObject(reqInfo);
  CommonACKInfo<SODeviceResourceList> respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;

  for (auto& reDevice : reqInfo.DeviceList) {
    SODeviceResourceInfo soDevice;
    soDevice.ID = reDevice.DeviceID;
    m_context->resourceMgr->GetSpots(reDevice.DeviceID, soDevice);
    respInfo.Values.Device.push_back(soDevice);
  }
  auto userDataPtr = std::make_shared<UserData>(respInfo);
  Info("SOResouce req info {}", req->Data());
  Info("SOResouce resp info {}", userDataPtr->Data());

  return userDataPtr;
}

//获取所有门配置信息
std::shared_ptr<UserData> CTCCServer::GetSmartDoor(const std::shared_ptr<UserData>& req) {
  GetSmartDoorAckInfo respInfo;
  respInfo.SUID = m_context->cfg->localInfoConf.SUID;

  DeviceList<SmartDoorDevice> deviceList;
  auto ret = m_context->dacMgr->GetAllDoor(deviceList);
  if (SUCCESS_X == ret) {
    respInfo.Result = EnumResult::SUCCESS;
    respInfo.Values = deviceList;
  } else {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCause = getErrMsg(ret);
    // todo 区分错误类型
    respInfo.FailureCode = EnmuFailure::OTHER_ERROR;
  }

  /********test*********/
  GetSmartDoorUserInfo userInfo;
  userInfo.SUID = m_context->cfg->localInfoConf.SUID;
  userInfo.ActionID = 104456;
  userInfo.DeviceID = "1160001";
  auto useReq = std::make_shared<UserData>(userInfo, 2, ' ');
  GetSmartDoorUser(useReq);
  /********test*********/

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSmartDoor(const std::shared_ptr<UserData>& req) {
  //门禁控制、加删卡等，指定客户端去订阅结果回调
  SetSmartDoorInfo reqInfo;
  Info("bnorth:{} Info\n{}", __FUNCTION__, req->Data());
  req->GetObject(reqInfo);

  SetSmartDoorAckInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.ActionID = reqInfo.ActionID;
  respInfo.DeviceID = reqInfo.Device.ID;
  if (m_context->dacMgr->SetSmartDoor(reqInfo)) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::OTHER_ERROR;
    respInfo.FailureCause = "SmartDoor params error";
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSmartDoorUser(const std::shared_ptr<UserData>& req) {
  //获取门禁授权信息，指定客户端去订阅结果回调
  GetSmartDoorUserInfo reqInfo;
  req->GetObject(reqInfo);

  GetSmartDoorUserAckInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.ActionID = reqInfo.ActionID;
  respInfo.DeviceID = reqInfo.DeviceID;
  if (m_context->dacMgr->GetSmartDoorUser(reqInfo)) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::OTHER_ERROR;
  }

  auto userData = std::make_shared<UserData>(respInfo);
  Info("smartdoor user: req = {}", req->Data());

  return userData;
}

}  // namespace xboard
}  // namespace xbrother