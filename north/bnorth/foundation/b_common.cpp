#include "b_common.h"

#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <string>

#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "pkg/util/system/systeam.h"

namespace xbrother {
namespace xboard {
BCommon::BCommon() {}
BCommon::~BCommon() {}
int BCommon::GetSysteamInfo(FSURunInfo &fsuInfo) {
  //获取cpu占用率
  fsuInfo.cpu = xbrother::util::GetCpuUsageRatio();
  //获取内存使用率
  fsuInfo.mem = xbrother::util::GetMemoryUsageRatio();
  //获取磁盘占用率
  fsuInfo.disk = xbrother::util::GetDiskUsageRatio();
  //获取本地时间
  fsuInfo.localtime = xbrother::util::GetLocalTime();
  return SUCCESS_X;
}

int BCommon::GetRegisterInfo(FUSRegisterInfo &registerInfo) {
  if (!xbrother::util::FileExist(m_registerPath)) {
    Error("{} not exst!", m_registerPath);
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsCfg;
  std::ifstream file(m_registerPath);
  if (!file.is_open()) {
    Error("{} open ftpconfig not exit!", m_registerPath);
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsCfg;
    if (jsCfg.is_discarded()) {
      Error("{} parse json error", m_registerPath);
      return RULE_PARSE_ERROR;
    }
    auto jsRgister = jsCfg["registerInfo"];
    if (jsRgister.contains("userName"))
      registerInfo.name = jsRgister["userName"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("pwd"))
      registerInfo.pwd = jsRgister["pwd"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuId"))
      registerInfo.fsuId = jsRgister["fsuId"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuIp"))
      registerInfo.fsuIp = jsRgister["fsuIp"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuMac"))
      registerInfo.fsuMac = jsRgister["fsuMac"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("fsuVer"))
      registerInfo.fsuVer = jsRgister["fsuVer"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("siteId"))
      registerInfo.siteId = jsRgister["siteId"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("siteName"))
      registerInfo.siteName = jsRgister["siteName"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("roomId"))
      registerInfo.roomId = jsRgister["roomId"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

    if (jsRgister.contains("roomName"))
      registerInfo.roomName = jsRgister["roomName"].get<std::string>();
    else
      return RULE_PARSE_ERROR;

  } catch (const std::exception &e) {
    Error("parse register_config error:{}", e.what());
    return RULE_PARSE_ERROR;
  }
  return SUCCESS_X;
}

int BCommon::SetRegisterInfo(const FUSRegisterInfo &registerInfo) {
  nlohmann::json jsRegCfg;
  nlohmann::json jsInfo;
  jsInfo["userName"] = registerInfo.name;
  jsInfo["pwd"] = registerInfo.pwd;
  jsInfo["fsuId"] = registerInfo.fsuId;
  jsInfo["fsuIp"] = registerInfo.fsuIp;
  jsInfo["fsuMac"] = registerInfo.fsuMac;
  jsInfo["fsuVer"] = registerInfo.fsuVer;
  jsInfo["siteId"] = registerInfo.siteId;
  jsInfo["siteName"] = registerInfo.siteName;
  jsInfo["roomId"] = registerInfo.roomId;
  jsInfo["roomName"] = registerInfo.roomName;
  jsRegCfg["registerInfo"] = jsInfo;

  //生成一个默认json文件
  std::ofstream outfile(m_registerPath.c_str());
  outfile << std::setw(4) << jsRegCfg << std::endl;
  return SUCCESS_X;
}

int BCommon::GetUpdateInterval(UpdateInterval &interval) {
  if (!xbrother::util::FileExist(m_intervalPath)) {
    Error("{} not exst!", m_intervalPath);
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsCfg;
  std::ifstream file(m_intervalPath);
  if (!file.is_open()) {
    Error("{} open update interval not exit!", m_intervalPath);
    return RULE_PARSE_ERROR;
  }

  try {
    file >> jsCfg;
    if (jsCfg.is_discarded()) {
      Error("parse json error");
      return RULE_PARSE_ERROR;
    }
    if (jsCfg.contains("interval"))
      interval.interval = jsCfg["interval"].get<int>();
    else
      return RULE_PARSE_ERROR;

  } catch (const std::exception &e) {
    Error("parse update interval error:{}", e.what());
    return RULE_PARSE_ERROR;
  }
  return SUCCESS_X;
}

int BCommon::SetUpdateInterval(const UpdateInterval &interval) {
  nlohmann::json jsCfg;
  jsCfg["interval"] = interval.interval;

  //生成一个默认json文件
  std::ofstream outfile(m_intervalPath.c_str());
  outfile << std::setw(4) << jsCfg << std::endl;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
