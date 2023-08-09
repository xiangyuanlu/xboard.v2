#include "HNEP_util.h"

#include "pkg/util/crypto/sha.h"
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
  alarmInfo->AlarmDesc = eventInfo->description;
  alarmInfo->AlarmFlag = eventInfo->state.status == Status::Born ? EnumFlag::BEGIN : EnumFlag::END;
  alarmInfo->AlarmLevel = EnumLevel(eventInfo->level);
  alarmInfo->AlarmRemark = "";  //预留字段,不赋值
  alarmInfo->AlarmTime = util::GetLocalTime(eventInfo->state.createtime);
  alarmInfo->EventValue = atof(eventInfo->state.snapshot.c_str());
  alarmInfo->ID = signalID;

  alarmInfo->DeviceID = deviceID;
  alarmInfo->NMAlarmID = eventInfo->extends;  //
  alarmInfo->SerialNo = eventInfo->guid;
  alarmInfo->SignalNumber = signalNum;

  return alarmInfo;
}

bool EventInfo2SaveEventInfo(std::shared_ptr<EventInfo>& eventInfo, HEEPEventData& data) {
  std::string deviceID, signalID, signalNum;
  if (!RuleID2SpotInfo(eventInfo->ruleId, deviceID, signalID, signalNum)) return false;

  data.AlarmDesc = eventInfo->description;
  data.AlarmFlag = eventInfo->state.status == Status::Born ? "BEGIN" : "END";
  data.AlarmLevel = std::to_string(int(eventInfo->level));
  data.AlarmRemark = "";  //预留字段,不赋值
  data.AlarmTime = util::GetLocalTime(eventInfo->state.createtime);
  data.EventValue = atof(eventInfo->state.snapshot.c_str());
  data.ID = signalID;

  data.deviceId = deviceID;
  data.NMAlarmID = eventInfo->extends;  //
  data.SerialNo = eventInfo->guid;
  data.SignalNumber = signalNum;

  return true;
}
bool RuleID2SpotInfo(const std::string& ruleID, std::string& deviceID, std::string& spID, std::string& spNum) {
  auto deviceIndex = ruleID.find("-");
  if (deviceIndex == std::string::npos) {
    //不属于B接口配置的告警规则,无法从ruleId获取DeviceID和SPID
    return false;
  }
  deviceID = ruleID.substr(0, deviceIndex);
  auto subStr = ruleID.substr(deviceIndex + 1);
  auto singnalIndex = ruleID.find("-");
  if (singnalIndex == std::string::npos) {
    //不属于B接口配置的告警规则,无法从ruleId获取DeviceID和SPID
    return false;
  }
  spID = subStr.substr(0, singnalIndex);
  spNum = subStr.substr(singnalIndex + 1);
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

}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother