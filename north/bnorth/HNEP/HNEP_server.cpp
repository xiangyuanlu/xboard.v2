#include "HNEP_server.h"

#include "HNEP_center.h"
#include "HNEP_define.h"
#include "HNEP_message.h"
#include "HNEP_stdconfig_option.h"
#include "HNEP_util.h"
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

using namespace hnep;

HNEPServer::HNEPServer(int threadNum, const std::string& wsdlPath) : SoapServer(threadNum, wsdlPath) {}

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
  m_router->AddRoute("SET_THRESHOLD", {"SET_THRESHOLD_ACK", ""},
                     std::bind(&HNEPServer::SetThreshold, this, std::placeholders::_1));
  m_router->AddRoute("GET_LOGININFO", {"GET_LOGININFO_ACK", ""},
                     std::bind(&HNEPServer::GetLogin, this, std::placeholders::_1));
  m_router->AddRoute("GET_FTP", {"GET_FTP_ACK", ""}, std::bind(&HNEPServer::GetFTP, this, std::placeholders::_1));
  m_router->AddRoute("SET_FTP", {"SET_FTP_ACK", ""}, std::bind(&HNEPServer::SetFTP, this, std::placeholders::_1));
  m_router->AddRoute("TIME_CHECK", {"TIME_CHECK_ACK", ""},
                     std::bind(&HNEPServer::TimeCheck, this, std::placeholders::_1));
  m_router->AddRoute("GET_FSUINFO", {"GET_FSUINFO_ACK", ""},
                     std::bind(&HNEPServer::GetFSUStatus, this, std::placeholders::_1));
  m_router->AddRoute("UPDATE_FSUINFO_INTERVAL", {"UPDATE_FSUINFO_INTERVAL_ACK", ""},
                     std::bind(&HNEPServer::UpdateFSUInterval, this, std::placeholders::_1));
  m_router->AddRoute("SET_FSUREBOOT", {"SET_FSUREBOOT_ACK", ""},
                     std::bind(&HNEPServer::SetFSUReboot, this, std::placeholders::_1));
  m_router->AddRoute("GET_DEV_CONF", {"GET_DEV_CONF_ACK", ""},
                     std::bind(&HNEPServer::GetDevConf, this, std::placeholders::_1));
  m_router->AddRoute("SET_DEV_CONF_DATA", {"SET_DEV_CONF_DATA_ACK", ""},
                     std::bind(&HNEPServer::SetDevConfData, this, std::placeholders::_1));
  m_router->AddRoute("GET_STORAGERULE", {"GET_STORAGERULE_ACK", ""},
                     std::bind(&HNEPServer::GetStorageRule, this, std::placeholders::_1));
  m_router->AddRoute("SET_STORAGERULE", {"SET_STORAGERULE_ACK", ""},
                     std::bind(&HNEPServer::SetStorageRule, this, std::placeholders::_1));
}

void HNEPServer::InitMessageProxy() {
  auto messageProxy = std::make_shared<SoapMessageProxy>(
      std::make_unique<SafetyStringConverter>(m_soapTemplateMgr.GetOutputTemplate(), ""),
      std::make_unique<SafetySoapMessageConverter>(m_soapTemplateMgr.GetInputTemplate(), "",
                                                   HNEPCenter::GetInstance().GetHNEPConfig()->debugConf.varifySign));
  m_router->InitMessageProxy(messageProxy);
}

//消息拦截
// 1过滤非本系统的SUID(由于协议不规范，某些报文可能没有FSUID)
std::shared_ptr<UserData> HNEPServer::MessageFilter(const std::shared_ptr<UserData>& req) {
  FSUInfo reqInfo;
  req->GetObject(reqInfo);
  const std::string& localSUID = HNEPCenter::GetInstance().GetHNEPConfig()->localInfoConf.FSUID;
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

std::shared_ptr<UserData> HNEPServer::GetData(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::SetPoint(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::GetThreshold(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::SetThreshold(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::GetLogin(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::GetFTP(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::SetFTP(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::TimeCheck(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::GetFSUStatus(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::UpdateFSUInterval(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::SetFSUReboot(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::GetDevConf(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::SetDevConfData(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::GetStorageRule(const std::shared_ptr<UserData>& req) { return nullptr; }

std::shared_ptr<UserData> HNEPServer::SetStorageRule(const std::shared_ptr<UserData>& req) { return nullptr; }

}  // namespace xboard
}  // namespace xbrother