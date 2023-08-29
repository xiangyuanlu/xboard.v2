#include "HNEP_util.h"

#include "pkg/util/crypto/sha.h"
#include "pkg/util/file/file.h"
#include "pkg/util/system/system.h"
#include "webservice/soap_define.h"
#include "webservice/soap_util.h"

namespace xbrother {
namespace xboard {
namespace hnep_util {

//组合两种ID：使用SignalID空格SignalNumber作为SPID
std::string CombineID(const std::string& spID, const std::string& spIndex) { return spID + ' ' + spIndex; }

std::shared_ptr<TAlarm> EventInfo2TAlarmInfo(std::shared_ptr<EventInfo>& eventInfo) {
  std::string deviceID, signalID, signalNum;
  if (!RuleID2SpotInfo(eventInfo->ruleId, deviceID, signalID, signalNum)) return nullptr;

  auto alarmInfo = std::make_shared<TAlarm>();

  alarmInfo->NMAlarmID = eventInfo->extends;
  alarmInfo->SeriaNo = eventInfo->guid;
  alarmInfo->DeviceID = deviceID;
  alarmInfo->ID = signalID;
  alarmInfo->SignalNumber = signalNum;

  //使用guid+状态标识唯一ID
  if (Status::Born == eventInfo->state.status) {
    alarmInfo->localID = eventInfo->guid + '0';
    alarmInfo->AlarmFlag = EnumFlag::BEGIN;
    alarmInfo->AlarmTime = util::GetLocalTime(eventInfo->state.createtime);
  } else {
    alarmInfo->localID = eventInfo->guid + '1';
    alarmInfo->AlarmFlag = EnumFlag::END;
    alarmInfo->AlarmTime = util::GetLocalTime(eventInfo->state.recovetime);
  }

  alarmInfo->AlarmDesc = eventInfo->description;
  alarmInfo->AlarmLevel = EnumLevel(eventInfo->level);
  alarmInfo->EventValue = atof(eventInfo->state.snapshot.c_str());

  return alarmInfo;
}

bool EventInfo2SaveEventInfo(std::shared_ptr<EventInfo>& eventInfo, HEEPEventData& data) {
  std::string deviceID, signalID, signalNum;
  if (!RuleID2SpotInfo(eventInfo->ruleId, deviceID, signalID, signalNum)) return false;

  data.AlarmDesc = eventInfo->description;
  data.AlarmFlag = eventInfo->state.status == Status::Born ? "BEGIN" : "END";
  data.AlarmLevel = std::to_string(int(eventInfo->level));
  // data.AlarmRemark = "";  //预留字段,不赋值
  data.AlarmTime = util::GetLocalTime(eventInfo->state.createtime);
  data.EventValue = eventInfo->state.snapshot;
  data.ID = signalID;

  data.deviceId = deviceID;
  data.NMAlarmID = eventInfo->extends;  //
  data.SeriaNo = eventInfo->guid;
  data.SignalNumber = signalNum;

  return true;
}

bool RuleID2SpotInfo(const std::string& ruleID, std::string& deviceID, std::string& spID, std::string& spNum) {
  auto deviceIndex = ruleID.find("-");
  if (deviceIndex == std::string::npos) return false;
  deviceID = ruleID.substr(0, deviceIndex);
  auto singnalIndex = ruleID.find("-", deviceIndex + 2);
  if (singnalIndex == std::string::npos) return false;
  spID = ruleID.substr(deviceIndex + 1, singnalIndex - deviceIndex - 1);
  spNum = ruleID.substr(singnalIndex + 1);
  return true;
}

std::string HNEPEscapeXML(const std::string& str) {
  // TODO优化替换算法
  std::string result;
  for (const char ch : str) {
    switch (ch) {
      case '<':
        result += "&lt;";
        break;
      case '>':
        result += "&gt;";
        break;
      default:
        result += ch;
        break;
    }
  }
  return result;
}

std::string HNEPStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(msgStr + timeStamp + m_password);
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  return m_template->Pack(HNEPEscapeXML(msgStr));
}

std::string HNEPStringConverter::ToSoapString(const SoapMessage& soapMessage, const std::string& reqHeader,
                                              std::string& outStr) {
  auto msgStr = soapMessage.ToString();

  auto timeStamp = GetCurrentTime();
  auto sign = crypto::SHA256(StringToUTF8(msgStr + timeStamp + m_password));
  //<Request TimeStamp="2023-01-01 00:00:01" Sign="9AD1D54518A21D15090B">
  auto frontHeader = "<" + reqHeader + " TimeStamp=\"" + timeStamp + "\" Sign=\"" + sign + "\">";

  msgStr = frontHeader + msgStr + "</" + reqHeader + ">";
  msgStr = MessageDefine::XML_DEFINE + msgStr;

  outStr = msgStr;

  return m_template->Pack(HNEPEscapeXML(msgStr));
}

//历史文件存储路径需要与ftp路径保持一致
bool UpdateFtpPath(std::string& ftpCfgPath, std::string& fileCfgPath) {
  if (!xbrother::util::FileExist(ftpCfgPath) || !xbrother::util::FileExist(ftpCfgPath)) {
    return false;
  }
  //修改ftp路径，都用默认路径。配置的路径无效，仅用于查看
  auto TFCardPath = xbrother::util::GetTFCardPath();
  std::string defaultFptPath;
  if (!TFCardPath.empty()) {
    defaultFptPath = TFCardPath + "/HNEPBNorth/HistoryData";
  } else {
    defaultFptPath = "/xbrother/app/xtemplate/norths/HNEPBNorth/HistoryData";
  }

  //修改ftp_config.json配置文件
  std::ifstream inFtpFile(ftpCfgPath);
  if (!inFtpFile.is_open()) return false;
  nlohmann::json jsFtpCfg;
  inFtpFile >> jsFtpCfg;
  inFtpFile.close();

  if (!jsFtpCfg.contains("ftpServer") || !jsFtpCfg["ftpServer"].contains("path")) return false;
  jsFtpCfg["ftpServer"]["path"] = defaultFptPath;

  std::ofstream outFtpFile(ftpCfgPath);
  if (!outFtpFile.is_open()) return false;
  outFtpFile << std::setw(4) << jsFtpCfg << std::endl;
  outFtpFile.close();

  //修改file_config.json配置文件
  std::ifstream inFile(fileCfgPath);
  if (!inFile.is_open()) return false;
  nlohmann::json jsFileCfg;
  inFile >> jsFileCfg;
  inFile.close();

  if (!jsFileCfg.contains("fileParam") || !jsFileCfg["fileParam"].contains("path")) return false;
  jsFileCfg["fileParam"]["path"] = defaultFptPath;

  std::ofstream outFile(fileCfgPath);
  if (!outFile.is_open()) return false;
  outFile << jsFileCfg.dump(4);
  outFile.close();
  return true;
}

}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother