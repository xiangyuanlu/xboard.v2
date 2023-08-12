#include "HNEP_server.h"

#include "HNEP_center.h"
#include "HNEP_context.h"
#include "HNEP_message.h"
#include "HNEP_util.h"
#include "hnep_resource/HNEP_container.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/system.h"
#include "webservice/soap_util.h"

namespace xbrother {
namespace xboard {

HNEPServer::HNEPServer(int threadNum, const std::string& wsdlPath)
    : SoapServer(threadNum, wsdlPath), m_context(nullptr) {}

void HNEPServer::Init(HNEPContext* context) {
  m_context = context;
  Init(m_context->cfg->serverOption);
}

void HNEPServer::Init(std::shared_ptr<SoapServerOption> serverOption) {
  //无白名单配置，白名单直接使用0.0.0.0
  serverOption->whiteList = {"0.0.0.0"};
  SoapServer::Init(serverOption);
}

//更新服务端运行时配置：报文模板、端口、路径、白名单
//有需要时自动重启服务
//返回更新是否成功
bool HNEPServer::UpdateOption(const nlohmann::json& sourceJson) {
  //完全信任前端配置的内容
  bool updateFlag = false;
  //模板配置
  auto FSU_inputTemplateIt = sourceJson.find(HNEPDefine::FSU_INPUT_TEMPLATE);
  auto FSU_outputTemplateIt = sourceJson.find(HNEPDefine::FSU_OUTPUT_TEMPLATE);

  //如果报文模板参数都为空，就用wsdl解析报文模板
  if (FSU_inputTemplateIt == sourceJson.end() || FSU_outputTemplateIt == sourceJson.end()) {
    updateFlag = true;
  } else {
    // TODO：提高比较效率
    if (m_serverOption->inputTemplate != *FSU_inputTemplateIt ||
        m_serverOption->outputTemplate != *FSU_outputTemplateIt) {
      m_serverOption->inputTemplate = *FSU_inputTemplateIt;
      m_serverOption->outputTemplate = *FSU_outputTemplateIt;
      updateFlag = true;
    }
  }
  if (updateFlag && !Update()) return false;
  updateFlag = false;
  //服务配置
  auto port = std::string(sourceJson[HNEPDefine::FSU_PORT]);
  auto address = std::string(sourceJson[HNEPDefine::FSU_ADDRESS]);
  if (port != m_serverOption->port || address != m_serverOption->address) {
    updateFlag = true;
  }
  m_serverOption->port = port;
  m_serverOption->address = address;
  if (updateFlag && !Start()) return false;
  return true;
}

//动态参数回显
bool HNEPServer::GetOption(nlohmann::json& result) {
  bool updateFlag = false;
  //报文模板
  if (result.find(HNEPDefine::FSU_INPUT_TEMPLATE) == result.end()) {
    std::string inTemp, outTemp;
    m_soapTemplateMgr.GetSourceTemplate(inTemp, outTemp);
    result[HNEPDefine::FSU_INPUT_TEMPLATE] = inTemp;
    result[HNEPDefine::FSU_OUTPUT_TEMPLATE] = outTemp;
    updateFlag = true;
  }
  return updateFlag;
}

//设置过滤器,注册业务接口
void HNEPServer::InitRoute() {
  m_router->SetMessageFilter(std::bind(&HNEPServer::MessageFilter, this, std::placeholders::_1));

  m_router->AddRoute("GET_DATA", {"GET_DATA_ACK", ""}, std::bind(&HNEPServer::GetData, this, std::placeholders::_1));
  m_router->AddRoute("SET_POINT", {"SET_POINT_ACK", ""}, std::bind(&HNEPServer::SetPoint, this, std::placeholders::_1));
  m_router->AddRoute("GET_THRESHOLD", {"GET_THRESHOLD_ACK", ""},
                     std::bind(&HNEPServer::GetThreshold, this, std::placeholders::_1));
  // m_router->AddRoute("SET_THRESHOLD", {"SET_THRESHOLD_ACK", ""},
  //                    std::bind(&HNEPServer::SetThreshold, this, std::placeholders::_1));
  m_router->AddRawRoute("GET_LOGININFO", {"GET_LOGININFO_ACK", ""},
                        std::bind(&HNEPServer::GetLogin, this, std::placeholders::_1, std::placeholders::_2));
  m_router->AddRoute("GET_FTP", {"GET_FTP_ACK", ""}, std::bind(&HNEPServer::GetFTP, this, std::placeholders::_1));
  m_router->AddRoute("SET_FTP", {"SET_FTP_ACK", ""}, std::bind(&HNEPServer::SetFTP, this, std::placeholders::_1));
  m_router->AddRoute("TIME_CHECK", {"TIME_CHECK_ACK", ""},
                     std::bind(&HNEPServer::TimeCheck, this, std::placeholders::_1));
  m_router->AddRoute("GET_FSUINFO", {"GET_FSUINFO_ACK", ""},
                     std::bind(&HNEPServer::GetFSUStatus, this, std::placeholders::_1));
  // m_router->AddRoute("UPDATE_FSUINFO_INTERVAL", {"UPDATE_FSUINFO_INTERVAL_ACK", ""},
  //                    std::bind(&HNEPServer::UpdateFSUInterval, this, std::placeholders::_1));
  // m_router->AddRoute("SET_FSUREBOOT", {"SET_FSUREBOOT_ACK", ""},
  //                    std::bind(&HNEPServer::SetFSUReboot, this, std::placeholders::_1));
  m_router->AddRoute("GET_DEV_CONF", {"GET_DEV_CONF_ACK", ""},
                     std::bind(&HNEPServer::GetDevConf, this, std::placeholders::_1));
  m_router->AddRoute("SET_DEV_CONF_DATA", {"SET_DEV_CONF_DATA_ACK", ""},
                     std::bind(&HNEPServer::SetDevConfData, this, std::placeholders::_1));
  m_router->AddRoute("GET_STORAGERULE", {"GET_STORAGERULE_ACK", ""},
                     std::bind(&HNEPServer::GetStorageRule, this, std::placeholders::_1));
  // m_router->AddRoute("SET_STORAGERULE", {"SET_STORAGERULE_ACK", ""},
  //                    std::bind(&HNEPServer::SetStorageRule, this, std::placeholders::_1));
}

void HNEPServer::InitMessageProxy() {
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_unique<SafetyStringConverter>(m_soapTemplateMgr.GetOutputTemplate(), ""),
      std::make_unique<SafetySoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate(), "",
                                                   m_context->cfg->debugConf.varifySign));
  m_router->InitMessageProxy(messageProxy);
}

//消息拦截
// 1过滤非本系统的SUID(由于协议不规范，某些报文可能没有FSUID)
std::shared_ptr<UserData> HNEPServer::MessageFilter(const std::shared_ptr<UserData>& req) {
  FSUInfo reqInfo;
  req->GetObject(reqInfo);
  const std::string& localSUID = m_context->cfg->localInfoConf.FSUID;
  if (!reqInfo.FSUID.empty() && reqInfo.FSUID != localSUID) {
    Error("bnorth: unknown FSUID:{}, local: {}", reqInfo.FSUID, localSUID);
    CommonACKInfo respInfo;
    respInfo.FSUID = localSUID;
    respInfo.Result = EnumResult::FAILURE;
    // respInfo.FailureCause = EnmuFailure::SUID_ERROR;
    return std::make_shared<UserData>(respInfo);
  }

  return nullptr;
}

// 设备ID。当为空，则返回该FSU所监控的所有设备的监控点的值；这种情况下，忽略IDs参数（即监控点ID列表）。
// 相应的监控点ID号。当为空，则返回该设备的所有监控点的值。
std::shared_ptr<UserData> HNEPServer::GetData(const std::shared_ptr<UserData>& req) {
  GetDataInfo reqInfo;
  req->GetObject(reqInfo);

  GetDataAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  respInfo.Result = EnumResult::SUCCESS;
  //获取全部测点的情况
  if (reqInfo.devices.empty()) {
    m_context->resourceMgr->GetAllResource(respInfo);
  } else {
    for (const auto& deviceSpotIDs : reqInfo.devices) {
      bool getSuccess;
      if (deviceSpotIDs.TSignalIDs.empty()) {
        //获取指定设备全部测点的情况
        getSuccess = m_context->resourceMgr->GetSpots(deviceSpotIDs.ID, respInfo);
      } else {
        //同时指定了设备和测点的情况
        auto spids = deviceSpotIDs.GetSPIDS();
        getSuccess = m_context->resourceMgr->GetSpots(deviceSpotIDs.ID, spids, respInfo);
      }
      //这里失败一定是设备ID不存在
      if (getSuccess) {
        respInfo.Values.devices.back().ID = deviceSpotIDs.ID;
      } else {
        respInfo.Result = EnumResult::FAILURE;
      }
    }
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::SetPoint(const std::shared_ptr<UserData>& req) {
  SetPointInfo reqInfo;
  req->GetObject(reqInfo);
  if (reqInfo.Values.devices.empty()) return nullptr;

  SetPointAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  respInfo.Result = EnumResult::SUCCESS;
  //每一组设备
  for (auto& deviceTSemaphores : reqInfo.Values.devices) {
    DeviceSetResults deviceSetResults;
    deviceSetResults.ID = deviceTSemaphores.ID;
    for (auto& t_Semaphore : deviceTSemaphores.TSemaphores) {
      ResourceIDContainer spotContainer;
      TSignalMeasurementId tSignalMeasurementId = {t_Semaphore.ID, t_Semaphore.SignalNumber};
      if (m_context->resourceMgr->GetSpot(deviceTSemaphores.ID, t_Semaphore.GetSPID(), spotContainer)) {
        int ctlResult = HNEPCenter::GetInstance().Control(spotContainer.GetResourceID(), t_Semaphore.SetupVal);
        if (ctlResult == SUCCESS_X) {
          deviceSetResults.SuccessList.emplace_back(tSignalMeasurementId);
          continue;
        }
        respInfo.FailureCause = getErrMsg(ctlResult);
      } else {
        respInfo.FailureCause = EnumFailureCause::SPOT_NOT_EXIST;
      }
      deviceSetResults.FailList.emplace_back(tSignalMeasurementId);
    }
    respInfo.devices.emplace_back(deviceSetResults);
  }
  if (respInfo.FailureCause.empty())
    respInfo.FailureCause = NULL_VALUE;
  else
    respInfo.Result = EnumResult::FAILURE;
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::GetThreshold(const std::shared_ptr<UserData>& req) {
  GetThresholdInfo reqInfo;
  req->GetObject(reqInfo);

  GetThresholdAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  //获取全部测点的情况
  if (reqInfo.devices.empty()) {
    m_context->resourceMgr->GetAllResource(respInfo);
  } else {
    for (const auto& deviceID : reqInfo.devices) {
      bool getSuccess = deviceID.ID.empty()
                            //获取指定设备全部测点的情况
                            ? m_context->resourceMgr->GetSpots(deviceID.ID, respInfo)
                            //同时指定了设备和测点的情况
                            : m_context->resourceMgr->GetSpots(deviceID.ID, deviceID.GetSPIDS(), respInfo);
      //这里失败一定是设备ID不存在
      if (getSuccess) {
        respInfo.Values.devices.back().ID = deviceID.ID;
      } else {
        // respInfo.FailureCode = EnmuFailure::DEVICEID_ERROR;
        respInfo.Result = EnumResult::FAILURE;
      }
    }
  }
  return std::make_shared<UserData>(respInfo);
}

// std::shared_ptr<UserData> HNEPServer::SetThreshold(const std::shared_ptr<UserData>& req) {
//   SetThresholdInfo reqInfo;
//   req->GetObject(reqInfo);

//   SetThresholdAckInfo respInfo;
//   respInfo.FSUID = reqInfo.FSUID;
//   respInfo.Result = EnumResult::SUCCESS;
//   for (auto& device : reqInfo.Values.devices) {
//     auto deviceID = device.ID;
//     DeviceSetResults retDevices;
//     retDevices.ID = deviceID;
//     for (auto& spot : device.TThreshold) {
//       auto spid = hnep_util::CombineID(spot.ID, spot.SignalNumber);
//       if (m_context->resourceMgr->SetSpot(deviceID, spid, spot)) {
//         retDevices.SuccessList.push_back({spot.ID, spot.SignalNumber});
//       } else {
//         retDevices.FailList.push_back({spot.ID, spot.SignalNumber});
//         respInfo.Result = EnumResult::FAILURE;
//       }
//     }
//     respInfo.devices.emplace_back(retDevices);
//   }

//   return std::make_shared<UserData>(respInfo);
// }

//根据请求的IP回复相应的注册信息，如果该IP不是注册机，返回第一个注册的信息
std::shared_ptr<UserData> HNEPServer::GetLogin(cinatra::request& rawRequest, const std::shared_ptr<UserData>& reqData) {
  if (m_context->clientMgr->Empty()) return nullptr;

  auto requestIP = GetRequestIP(rawRequest);
  std::shared_ptr<HNEPClient> clientPtr = nullptr;
  for (auto& clientIt : m_context->clientMgr->GetAllClients()) {
    if (clientIt.second->LoginInIP(requestIP)) {
      clientPtr = clientIt.second;
      break;
    }
  }
  if (!clientPtr) {
    clientPtr = m_context->clientMgr->GetVIPClient();
    if (!clientPtr) return nullptr;
  }

  GetLoginInfo reqInfo;
  reqData->GetObject(reqInfo);
  LoginInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  respInfo.FSUIP = m_context->cfg->localInfoConf.FSUIP;
  respInfo.FSUMAC = m_context->cfg->localInfoConf.FSUMAC;
  respInfo.FSUVER = m_context->cfg->localInfoConf.FSUVER;
  clientPtr->GetLoginInfo(respInfo.UserName, respInfo.PassWord);

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::GetFTP(const std::shared_ptr<UserData>& req) {
  if (!m_context->ftpServerMgr) {
    Error("bnorth Get ftp server error");
    return nullptr;
  }

  GetFTPInfo reqInfo;
  req->GetObject(reqInfo);
  GetFTPAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  respInfo.Result = EnumResult::SUCCESS;
  // 获取配置
  FTPConfig ftpCfg;
  m_context->ftpServerMgr->GetFTPInfo(ftpCfg);
  respInfo.UserName = ftpCfg.scUser.userName;
  respInfo.PassWord = ftpCfg.scUser.userPwd;

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::SetFTP(const std::shared_ptr<UserData>& req) {
  if (!m_context->ftpServerMgr) {
    Error("bnorth Get ftp server error");
    return nullptr;
  }
  SetFTPInfo reqInfo;
  req->GetObject(reqInfo);
  SetFTPAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  if (!reqInfo.UserName.empty() && !reqInfo.PassWord.empty()) {
    //设在配置
    FTPConfig ftpCfg;
    m_context->ftpServerMgr->GetFTPInfo(ftpCfg);
    ftpCfg.scUser.userName = reqInfo.UserName;
    ftpCfg.scUser.userPwd = reqInfo.PassWord;
    m_context->ftpServerMgr->SetFTPInfo(ftpCfg);
    respInfo.Result = EnumResult::SUCCESS;
    Info("bnorth  SetSUFtp  success");
  } else {
    respInfo.Result = EnumResult::FAILURE;
    Error("bnorth  SetSUFtp  error");
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::TimeCheck(const std::shared_ptr<UserData>& req) {
  TimeCheckInfo reqInfo;
  req->GetObject(reqInfo);

  TimeCheckAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;

  if (reqInfo.Time.Year <= 1970 || reqInfo.Time.Month <= 0 || reqInfo.Time.Month > 12 || reqInfo.Time.Day <= 0 ||
      reqInfo.Time.Day > xbrother::util::GetDaysInMonth(reqInfo.Time.Year, reqInfo.Time.Month) ||
      reqInfo.Time.Hour < 0 || reqInfo.Time.Hour > 24 || reqInfo.Time.Minute < 0 || reqInfo.Time.Minute > 60 ||
      reqInfo.Time.Second < 0 || reqInfo.Time.Second > 60) {
    // respInfo.FailureCode = "";
    respInfo.Result = EnumResult::FAILURE;
    // respInfo.FailureCode = EnmuFailure::DATA_FORMAT_ERROR;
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

std::shared_ptr<UserData> HNEPServer::GetFSUStatus(const std::shared_ptr<UserData>& req) {
  GetFSUStatusInfo reqInfo;
  req->GetObject(reqInfo);
  GetFSUStatusAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  respInfo.Result = EnumResult::SUCCESS;
  std::stringstream cpuStream, memStream;
  cpuStream << std::fixed << std::setprecision(2) << xbrother::util::GetCpuUsageRatio() << "%";
  memStream << std::fixed << std::setprecision(2) << xbrother::util::GetMemoryUsageRatio1() << "%";
  respInfo.TFSUStatus.CPUUsage = atof(cpuStream.str().c_str());
  respInfo.TFSUStatus.MEMUsage = atof(memStream.str().c_str());
  respInfo.TFSUStatus.HardDiskUsage = 0.f;

  return std::make_shared<UserData>(respInfo);
}

// std::shared_ptr<UserData> HNEPServer::UpdateFSUInterval(const std::shared_ptr<UserData>& req) { return nullptr; }

// std::shared_ptr<UserData> HNEPServer::SetFSUReboot(const std::shared_ptr<UserData>& req) {
//   SetFSURebootInfo reqInfo;
//   req->GetObject(reqInfo);

//   SetFSURebootAckInfo respInfo;
//   respInfo.FSUID = reqInfo.FSUID;
//   respInfo.Result = EnumResult::SUCCESS;

//   Info("bnorth:SU Reboot Start");

//   if (xbrother::util::Reboot() != 0) {
//     respInfo.Result = EnumResult::FAILURE;
//     Error("bnorth: reboot error");
//   }

//   return std::make_shared<UserData>(respInfo);
// }

std::shared_ptr<UserData> HNEPServer::GetDevConf(const std::shared_ptr<UserData>& req) {
  GetDevConfInfo reqInfo;
  req->GetObject(reqInfo);

  GetDevConfAckInfo respInfo;
  TDevConf tDevConf;
  if (m_context->resourceMgr->GetDeviceSpots(reqInfo.DeviceID, tDevConf)) {
    //全局信息
    tDevConf.SiteID = m_context->cfg->localInfoConf.SiteID;
    tDevConf.RoomID = m_context->cfg->localInfoConf.RoomID;
    tDevConf.SiteName = m_context->cfg->localInfoConf.SiteName;
    tDevConf.RoomName = m_context->cfg->localInfoConf.RoomName;

    respInfo.Values.devices.emplace_back(tDevConf);
    respInfo.Result = EnumResult::SUCCESS;
    respInfo.FailureCause = NULL_VALUE;
  } else {
    respInfo.Result = EnumResult::FAILURE;
    respInfo.FailureCause = EnumFailureCause::DEVICE_NOT_EXIST;
  }
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::SetDevConfData(const std::shared_ptr<UserData>& req) {
  SetDevConfDataInfo reqInfo;
  req->GetObject(reqInfo);

  SetDevConfDataAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  respInfo.Result = EnumResult::SUCCESS;
  for (auto& deviceIt : reqInfo.Values.devices) {
    m_context->resourceMgr->SetDevice(deviceIt.DeviceID, deviceIt);

    respInfo.SuccessList.emplace_back(IDInfo(deviceIt.DeviceID));
  }
  m_context->resourceMgr->SaveFile();

  respInfo.FailureCause = NULL_VALUE;
  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> HNEPServer::GetStorageRule(const std::shared_ptr<UserData>& req) {
  GetStorageRuleInfo reqInfo;
  req->GetObject(reqInfo);

  GetStorageRuleAckInfo respInfo;
  respInfo.FSUID = reqInfo.FSUID;
  //获取全部测点的情况
  if (reqInfo.devices.empty()) {
    m_context->resourceMgr->GetAllResource(respInfo);
  } else {
    for (const auto& deviceID : reqInfo.devices) {
      bool getSuccess = deviceID.ID.empty()
                            //获取指定设备全部测点的情况
                            ? m_context->resourceMgr->GetSpots(deviceID.ID, respInfo)
                            //同时指定了设备和测点的情况
                            : m_context->resourceMgr->GetSpots(deviceID.ID, deviceID.GetSPIDS(), respInfo);
      //这里失败一定是设备ID不存在
      if (getSuccess) {
        respInfo.Values.devices.back().ID = deviceID.ID;
      } else {
        // respInfo.FailureCode = EnmuFailure::DEVICEID_ERROR;
        respInfo.Result = EnumResult::FAILURE;
      }
    }
  }
  return std::make_shared<UserData>(respInfo);
}

// std::shared_ptr<UserData> HNEPServer::SetStorageRule(const std::shared_ptr<UserData>& req) {
//   SetStorageRuleInfo reqInfo;
//   req->GetObject(reqInfo);

//   SetStorageRuleAckInfo respInfo;
//   respInfo.FSUID = reqInfo.FSUID;
//   respInfo.Result = EnumResult::SUCCESS;
//   for (auto& device : reqInfo.Values.devices) {
//     auto deviceID = device.ID;
//     DeviceSetResults retDevices;
//     retDevices.ID = deviceID;
//     for (auto& spot : device.TStorageRule) {
//       auto spid = hnep_util::CombineID(spot.ID, spot.SignalNumber);
//       if (m_context->resourceMgr->SetSpot(deviceID, spid, spot)) {
//         retDevices.SuccessList.push_back({spot.ID, spot.SignalNumber});
//       } else {
//         retDevices.FailList.push_back({spot.ID, spot.SignalNumber});
//         respInfo.Result = EnumResult::FAILURE;
//       }
//     }
//     respInfo.devices.emplace_back(retDevices);
//   }

//   return std::make_shared<UserData>(respInfo);
// }

}  // namespace xboard
}  // namespace xbrother