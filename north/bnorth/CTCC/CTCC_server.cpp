#include "CTCC_server.h"

#include "CTCC_center.h"
#include "CTCC_define.h"
#include "CTCC_message.h"
#include "CTCC_stdconfig_option.h"
#include "CTCC_util.h"
#include "alarm/b_alarm_mgr.h"
#include "container/control_spot_container.h"
#include "container/t_semaphore_container.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"
#include "pkg/util/system/system.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

using namespace ctcc;

CTCCServer::CTCCServer(int threadNum, const std::string& wsdlPath) : SoapServer(threadNum, wsdlPath) {}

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
  const std::string& localSUID = CTCCCenter::GetInstance().GetCTCCConfig()->localInfoConf.SUID;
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
}

void CTCCServer::InitMessageProxy() {
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_unique<SafetyStringConverter>(m_soapTemplateMgr.GetOutputTemplate(), ""),
      std::make_unique<SafetySoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate(), "",
                                                   CTCCCenter::GetInstance().GetCTCCConfig()->debugConf.varifySign));
  m_router->InitMessageProxy(messageProxy);
}

std::shared_ptr<UserData> CTCCServer::SetSCIP(const std::shared_ptr<UserData>& req) {
  SetSCIPInfo reqInfo;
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
  for (auto clientIt : CTCCCenter::GetInstance().GetClientMgr()->GetAllClients()) {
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
    respInfo.FileList.ConfigList.push_back({file});
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetFactoryConfig(const std::shared_ptr<UserData>& req) {
  FactoryConfigInfo reqInfo;
  req->GetObject(reqInfo);
  SetFactoryConfigACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;

  std::vector<std::string> vecFiles;
  for (auto& file : reqInfo.FileList.ConfigList) {
    vecFiles.push_back(file.FileName);
  }

  //

  if (CTCCCenter::GetInstance().SetFactoryConfig(vecFiles)) {
    respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
  }

  for (auto& file : vecFiles) {
    respInfo.FileList.SuccessFileList.ConfigList.push_back({file});
  }

  return std::make_shared<UserData>(respInfo);
  return nullptr;
}

std::shared_ptr<UserData> CTCCServer::GetSPConfigOption(const std::shared_ptr<UserData>& req) {
  GetDataInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.DeviceList.empty()) return nullptr;

  CommonACKInfo<DeviceList<DeviceConfigOptionInfo>> respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;
  //获取全部测点的情况
  if (ctcc_util::CheckThridDIDRefersALL(reqInfo.DeviceList.begin()->ID)) {
    std::set<std::string> devicesIDS;
    // CTCCCenter::GetInstance().GetAlarmMgr()->GetDevices(devicesIDS);
    CTCCCenter::GetInstance().GetRuleDataMgr()->GetDevices(devicesIDS);
    for (auto& deviceID : devicesIDS) {
      DeviceConfigOptionInfo devicesInfo;
      devicesInfo.ID = deviceID;
      std::vector<ResourceData> DeRes;
      // CTCCCenter::GetInstance().GetAlarmMgr()->GetDecivceResource(deviceID, DeRes);
      CTCCCenter::GetInstance().GetRuleDataMgr()->GetDecivceRules(deviceID, DeRes);
      for (auto& res : DeRes) {
        SPConfigOptionInfo sps;
        sps.Type = EnumType(atoi(res.SPType.c_str()));
        sps.SPID = res.SPID;
        sps.OptionID = EnumConfigOption(atoi(res.optionID.c_str()));
        devicesInfo.TConfigOption.push_back(sps);
      }
      respInfo.Values.devices.push_back(devicesInfo);
    }

  } else {
    for (const auto& deviceID : reqInfo.DeviceList) {
      if (deviceID.SPIDs.empty()) continue;
      DeviceConfigOptionInfo devicesInfo;
      if (ctcc_util::CheckSPIDRefersALL(*deviceID.SPIDs.begin())) {
        //获取指定设备全部测点的情况
        std::vector<ResourceData> DeRes;
        // CTCCCenter::GetInstance().GetAlarmMgr()->GetDecivceResource(deviceID.ID, DeRes);
        CTCCCenter::GetInstance().GetRuleDataMgr()->GetDecivceRules(deviceID.ID, DeRes);
        for (auto& res : DeRes) {
          SPConfigOptionInfo sps;
          sps.Type = EnumType(atoi(res.SPType.c_str()));
          sps.SPID = res.SPID;
          sps.OptionID = EnumConfigOption(atoi(res.optionID.c_str()));
          devicesInfo.TConfigOption.push_back(sps);
        }
      } else {
        //同时指定了设备和测点的情况
        for (auto& spid : deviceID.SPIDs) {
          ResourceData res;
          std::string id = deviceID.ID + "-" + spid;
          // CTCCCenter::GetInstance().GetAlarmMgr()->GetResourceData(id, res);
          CTCCCenter::GetInstance().GetRuleDataMgr()->GetRuleData(id, res);
          SPConfigOptionInfo sps;
          sps.Type = EnumType(atoi(res.SPType.c_str()));
          sps.SPID = res.SPID;
          sps.OptionID = EnumConfigOption(atoi(res.optionID.c_str()));
          devicesInfo.TConfigOption.push_back(sps);
        }
      }
      devicesInfo.ID = deviceID.ID;
      respInfo.Values.devices.push_back(devicesInfo);
    }
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSPConfigOption(const std::shared_ptr<UserData>& req) {
  SetConfigOptionInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.Values.devices.empty()) return nullptr;
  SetConfigOptionACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  respInfo.Result = EnumResult::SUCCESS;

  for (auto& device : reqInfo.Values.devices) {
    auto deviceID = device.ID;
    SetConfigOptionResult deviceList;
    deviceList.ID = deviceID;
    for (auto& spInfo : device.TConfigOption) {
      if (int(spInfo.OptionID) > 4 || int(spInfo.OptionID) <= 0) {
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCause = EnmuFailure::STDCONFIG_ERROR;
        deviceList.FailList.push_back(spInfo.SPID);
        continue;
      }
      std::string id = deviceID + "-" + spInfo.SPID;
      ResourceData data;
      StdConfigOption cfg;
      // bool retRes = CTCCCenter::GetInstance().GetAlarmMgr()->GetResourceData(id, data);
      bool retRes = CTCCCenter::GetInstance().GetRuleDataMgr()->GetRuleData(id, data);
      auto newSpid = spInfo.SPID.substr(0, 8);  //只取spid的前八位
      auto retCfg = StdOptionMgr::GetInstance().GetStdConfig(newSpid, int(spInfo.OptionID), cfg);
      if (!retRes || !retCfg) {
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCause = EnmuFailure::SPID_ERROR;
        deviceList.FailList.push_back(spInfo.SPID);
        continue;
      }
      data.absoluteVal = cfg.absoluteVal;
      data.alarmLevel = cfg.alarmLevel;
      data.alarmThreshold = cfg.alarmThreshold;
      data.endDelay = cfg.endDelay;
      data.optionID = cfg.optionID;
      data.period = cfg.period;
      data.relativeVal = cfg.relativeVal;
      data.startDelay = cfg.startDelay;
      ResourceMgr::GetInstance()->SetRow(id, cfg);
      // int ret = CTCCCenter::GetInstance().GetAlarmMgr()->SetResourceData(id, data);
      // int ret = CTCCCenter::GetInstance().GetAlarmMgr()->SetAlarmRule(id, data);
      // ret = CTCCCenter::GetInstance().GetStorageMgr()->SetStorageRuleData(id, data);
      auto ret = CTCCCenter::GetInstance().GetRuleDataMgr()->SetRuleData(id, data);
      if (ret) {
        deviceList.SuccessList.push_back(spInfo.SPID);
      } else {
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCause = EnmuFailure::DATA_FORMAT_ERROR;
        deviceList.FailList.push_back(spInfo.SPID);
      }
    }
    respInfo.DeviceList.push_back(deviceList);
  }

  ResourceMgr::GetInstance()->SaveFile();
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetData(const std::shared_ptr<UserData>& req) {
  GetDataInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.DeviceList.empty()) return nullptr;

  CommonACKInfo<DeviceList<DeviceTSemaphores>> respInfo;
  respInfo.SUID = reqInfo.SUID;
  bool getSuccess;
  //获取全部测点的情况
  if (ctcc_util::CheckThridDIDRefersALL(reqInfo.DeviceList.begin()->ID)) {
    AllTSemaphoreContainer tSemaphoresContainer;
    getSuccess = ResourceMgr::GetInstance()->GetAllResource(tSemaphoresContainer);
    if (getSuccess) tSemaphoresContainer.GetAllDeviceTSemaphores(respInfo.Values);
  } else {
    for (const auto& deviceID : reqInfo.DeviceList) {
      if (deviceID.SPIDs.empty()) continue;
      DeviceTSemaphores deviceSpots;
      TSemaphoresContainer spotsContainer;
      if (ctcc_util::CheckSPIDRefersALL(*deviceID.SPIDs.begin())) {
        //获取指定设备全部测点的情况
        getSuccess = ResourceMgr::GetInstance()->GetSpots(deviceID.ID, spotsContainer);
      } else {
        //同时指定了设备和测点的情况
        getSuccess = ResourceMgr::GetInstance()->GetSpots(deviceID.ID, deviceID.SPIDs, spotsContainer);
      }
      if (!getSuccess) break;
      deviceSpots.ID = deviceID.ID;
      spotsContainer.GetTSemaphores(deviceSpots.TSemaphores);
      if (!spotsContainer.GetNotFoundSpids().empty()) {
        respInfo.Result = EnumResult::FAILURE;
        respInfo.FailureCode = EnmuFailure::SPID_ERROR;
        for (const auto& spid : spotsContainer.GetNotFoundSpids()) {
          respInfo.FailureCause += (spid + ":" + EnmuFailure::SPID_ERROR + ";");
        }
      }
      respInfo.Values.devices.push_back(deviceSpots);
    }
  }
  if (getSuccess) {
    if (respInfo.Result.empty()) respInfo.Result = EnumResult::SUCCESS;
  } else {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCode = EnmuFailure::OTHER_ERROR;
    Error("bnorth: spot config error when SC GetData, check resource index or mapper file in {}",
          CTCCCenter::GetInstance().GetCTCCConfig()->commonConf.BNorthHome);
  }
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
  CTCCCenter::GetInstance().GetAlarmMgr()->GetAllActiveAlarm(mapActive);
  for (auto& valuePair : mapActive) {
    TAlarmInfo alarm;
    int index = valuePair.second.ruleId.find("-");
    std::string deviceID = valuePair.second.ruleId.substr(0, index);  //第三方的设备id
    std::string spid = valuePair.second.ruleId.substr(index + 1);     //第三方的设备id
    alarm.SUID = reqInfo.SUID;
    alarm.SerialNo = valuePair.second.guid;
    alarm.DeviceID = deviceID;
    alarm.SPID = spid;
    alarm.AlarmDesc = valuePair.second.description;
    alarm.StartTime = xbrother::util::GetLocalTime(valuePair.second.state.createtime);
    alarm.EndTime = xbrother::util::GetLocalTime(valuePair.second.state.recovetime);
    alarm.AlarmLevel = EnumAlarmLevel(valuePair.second.level);
    alarm.AlarmFlag = valuePair.second.state.status == Status::Born ? EnumFlag::BEGIN : EnumFlag::END;
    alarm.TriggerVal = atof(valuePair.second.state.snapshot.c_str());
    respInfo.Values.TAlarmList.emplace_back(alarm);
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetRMCtrlCmd(const std::shared_ptr<UserData>& req) {
  SetRMCtrlCmdInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.Values.devices.empty()) return nullptr;

  SetRMCtrlCmdACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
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
          if (!ResourceMgr::GetInstance()->GetSpot(deviceTSemaphores.ID, t_Semaphore.SPID, spotContainer)) {
            errCause = EnmuFailure::SPID_ERROR;
          } else {
            CTCCCenter::GetInstance().Control(spotContainer.GetResourceID(), spotContainer.GetDOValue(), errCause);
          }
        } break;
        //遥调,使用值
        case EnumType::AO: {
          if (t_Semaphore.MeasuredVal.empty()) {
            errCause = EnmuFailure::CTRL_PARA_ERROR;
            break;
          }
          AOContainer spotContainer;
          if (!ResourceMgr::GetInstance()->GetSpot(deviceTSemaphores.ID, t_Semaphore.SPID, spotContainer)) {
            errCause = EnmuFailure::SPID_ERROR;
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
  if (respInfo.Result.empty()) respInfo.Result = EnumResult::SUCCESS;
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::GetSUFtp(const std::shared_ptr<UserData>& req) {
  if (!CTCCCenter::GetInstance().GetFTPServerMgr()) {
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
  CTCCCenter::GetInstance().GetFTPServerMgr()->GetFTPInfo(ftpCfg);
  respInfo.UserName = ftpCfg.scUser.userName;
  respInfo.Password = ftpCfg.scUser.userPwd;
  respInfo.FTPPort = ftpCfg.port;

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSUFtp(const std::shared_ptr<UserData>& req) {
  if (!CTCCCenter::GetInstance().GetFTPServerMgr()) {
    Error("bnorth Get ftp server error");
    return nullptr;
  }
  SetFTPInfo reqInfo;
  req->GetObject(reqInfo);
  CommonACKInfo respInfo;
  respInfo.SUID = reqInfo.SUID;
  if (!reqInfo.FTPPort.empty() && !reqInfo.UserName.empty() && !reqInfo.Password.empty()) {
    //设在配置
    FTPConfig ftpCfg;
    CTCCCenter::GetInstance().GetFTPServerMgr()->GetFTPInfo(ftpCfg);
    ftpCfg.scUser.userName = reqInfo.UserName;
    ftpCfg.scUser.userPwd = reqInfo.Password;
    ftpCfg.port = reqInfo.FTPPort;
    CTCCCenter::GetInstance().GetFTPServerMgr()->SetFTPInfo(ftpCfg);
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
    Error("data format  error");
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
    } else {
      respInfo.Result = EnumResult::FAILURE;
      Error("bnorth  SetTime  error");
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

  auto clientSentStatus = CTCCCenter::GetInstance().GetClientMgr()->GetClientsSentStatus();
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
  cpuStream << std::fixed << std::setprecision(2) << xbrother::util::GetCpuUsageRatio() << "%";
  memStream << std::fixed << std::setprecision(2) << xbrother::util::GetMemoryUsageRatio1() << "%";
  respInfo.Status.CPUUsage = cpuStream.str();
  respInfo.Status.MEMUsage = memStream.str();
  respInfo.Status.SUDate = xbrother::util::GetLocalTime();

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCCServer::SetSUReboot(const std::shared_ptr<UserData>& req) {
  SUIDInfo reqInfo;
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

std::shared_ptr<UserData> CTCCServer::GetSOResInfo(const std::shared_ptr<UserData>& req) { return nullptr; }

}  // namespace xboard
}  // namespace xbrother