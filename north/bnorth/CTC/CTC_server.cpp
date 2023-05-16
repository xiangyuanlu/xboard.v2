#include "CTC_server.h"

#include "CTC_message.h"
#include "container/t_semaphore_container.h"
#include "resource/resource_mgr.h"
#include "src/b_center.h"

namespace xbrother {
namespace xboard {

CTCServer::CTCServer(int threadNum) : SoapServer(threadNum) {}

//注册业务接口
void CTCServer::InitRoute() {
  m_router->AddRoute("SET_SCIP", {"SET_SCIP_ACK", "106"}, std::bind(&CTCServer::SetSCIP, this, std::placeholders::_1));
  m_router->AddRoute("GET_SCHEMECONFIG", {"GET_SCHEMECONFIG_ACK", "204"},
                     std::bind(&CTCServer::GetSchemeConfig, this, std::placeholders::_1));
  m_router->AddRoute("SET_SCHEMECONFIG", {"SET_SCHEMECONFIG_ACK", "206"},
                     std::bind(&CTCServer::SetSchemeConfig, this, std::placeholders::_1));
  m_router->AddRoute("GET_FACTORYCONFIG", {"GET_FACTORYCONFIG_ACK", "306"},
                     std::bind(&CTCServer::GetFactoryConfig, this, std::placeholders::_1));
  m_router->AddRoute("SET_FACTORYCONFIG", {"SET_FACTORYCONFIG_ACK", "308"},
                     std::bind(&CTCServer::SetFactoryConfig, this, std::placeholders::_1));
  m_router->AddRoute("GET_SPCONFIGOPTION", {"GET_SPCONFIGOPTION_ACK", "402"},
                     std::bind(&CTCServer::GetSPConfigOption, this, std::placeholders::_1));
  m_router->AddRoute("SET_SPCONFIGOPTION", {"SET_SPCONFIGOPTION_ACK", "404"},
                     std::bind(&CTCServer::SetSPConfigOption, this, std::placeholders::_1));
  m_router->AddRoute("GET_DATA", {"GET_DATA_ACK", "502"}, std::bind(&CTCServer::GetData, this, std::placeholders::_1));
  m_router->AddRoute("ASK_TODAYHISDATA", {"ASK_TODAYHISDATA_ACK", "504"},
                     std::bind(&CTCServer::AskTodayHistory, this, std::placeholders::_1));
  m_router->AddRoute("GET_ACTIVEALARM", {"GET_ACTIVEALARM_ACK", "604"},
                     std::bind(&CTCServer::GetActiveAlarm, this, std::placeholders::_1));
  m_router->AddRoute("SET_RMCTRLCMD", {"SET_RMCTRLCMD_ACK", "702"},
                     std::bind(&CTCServer::SetRMCtrlCmd, this, std::placeholders::_1));
  m_router->AddRoute("GET_SUFTP", {"GET_SUFTP_ACK", "802"},
                     std::bind(&CTCServer::GetSUFtp, this, std::placeholders::_1));
  m_router->AddRoute("SET_SUFTP", {"SET_SUFTP_ACK", "804"},
                     std::bind(&CTCServer::SetSUFtp, this, std::placeholders::_1));
  m_router->AddRoute("SET_TIME", {"SET_TIME_ACK", "902"}, std::bind(&CTCServer::SetTime, this, std::placeholders::_1));
  m_router->AddRoute("GET_SUINFO", {"GET_SUINFO_ACK", "1002"},
                     std::bind(&CTCServer::GetSUInfo, this, std::placeholders::_1));
  m_router->AddRoute("SET_SUREBOOT", {"SET_SUREBOOT_ACK", "1102"},
                     std::bind(&CTCServer::SetSUReboot, this, std::placeholders::_1));
  m_router->AddRoute("GET_SORESINFO", {"GET_SORESINFO_ACK", "1104"},
                     std::bind(&CTCServer::GetSOResInfo, this, std::placeholders::_1));
}

void CTCServer::UpdateMessageProxy() {
  auto messageProxy =
      std::make_shared<SoapMessageProxy>(std::make_unique<SafetyStringConverter>(m_outputTemplate, m_signPassword),
                                         std::make_unique<SafetySoapMessageConverter>(m_inputTemplate, m_signPassword));
  m_router->SetMessageProxy(messageProxy);
}

std::shared_ptr<UserData> CTCServer::SetSCIP(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetSchemeConfig(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetSchemeConfig(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetFactoryConfig(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetFactoryConfig(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetSPConfigOption(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetSPConfigOption(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetData(const std::shared_ptr<UserData>& req) {
  GetDataInfo reqInfo;
  req->GetObject(reqInfo);

  ValuesACKInfo<DeviceList<DeviceTSemaphores>> respInfo;
  respInfo.SUID = reqInfo.SUID;
  for (const auto& deviceID : reqInfo.DeviceList) {
    DeviceTSemaphores deviceSpots;

    deviceSpots.ID = deviceID.ID;
    TSemaphoresContainer spotsContainer;
    ResourceMgr::GetInstance()->GetSpots(deviceID.ID, deviceID.SPIDs, spotsContainer);
    spotsContainer.GetTSemaphores(deviceSpots.TSemaphores);

    respInfo.Values.devices.push_back(deviceSpots);
  }

  return std::make_shared<UserData>(respInfo);
}

std::shared_ptr<UserData> CTCServer::AskTodayHistory(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetActiveAlarm(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetRMCtrlCmd(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetSUFtp(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetSUFtp(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetTime(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetSUInfo(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::SetSUReboot(const std::shared_ptr<UserData>& req) {}

std::shared_ptr<UserData> CTCServer::GetSOResInfo(const std::shared_ptr<UserData>& req) {}

}  // namespace xboard
}  // namespace xbrother