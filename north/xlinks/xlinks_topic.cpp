#include "xlinks_topic.h"

namespace xbrother {
namespace xboard {

XlinksTopic::XlinksTopic(const TopicConfig& config) : m_config(config) {
  UpdateInternalCache();
}

void XlinksTopic::UpdateConfig(const TopicConfig& config) {
  m_config = config;
  UpdateInternalCache();
}

void XlinksTopic::UpdateInternalCache() {
  m_prefix = "/" + m_config.productId + "/" + m_config.deviceId;
}

// === 网关 Topic（采集器） ===

std::string XlinksTopic::GetGatewayOnline() const {
  return m_prefix + "/online";
}

std::string XlinksTopic::GetGatewayOffline() const {
  return m_prefix + "/offline";
}

std::string XlinksTopic::GetGatewayPropertiesReport() const {
  return m_prefix + "/properties/report";
}

std::string XlinksTopic::GetGatewayPropertiesReadReply() const {
  return m_prefix + "/properties/read/reply";
}

std::string XlinksTopic::GetGatewayPropertiesWriteReply() const {
  return m_prefix + "/properties/write/reply";
}

std::string XlinksTopic::GetGatewayStateCheckReply() const {
  return m_prefix + "/state-check/reply";
}

std::string XlinksTopic::GetGatewayEvent(const std::string& eventId) const {
  return m_prefix + "/event/" + eventId;
}

std::string XlinksTopic::GetGatewayPropertiesRead() const {
  return m_prefix + "/properties/read";
}

std::string XlinksTopic::GetGatewayPropertiesWrite() const {
  return m_prefix + "/properties/write";
}

std::string XlinksTopic::GetGatewayFunctionInvoke() const {
  return m_prefix + "/function/invoke";
}

std::string XlinksTopic::GetGatewayStateCheck() const {
  return m_prefix + "/state-check";
}

// === 子设备 Topic ===

std::string XlinksTopic::GetChildDeviceConnected(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/connected";
}

std::string XlinksTopic::GetChildDeviceDisconnect(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/disconnect";
}

std::string XlinksTopic::GetChildDevicePropertiesReport(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/properties/report";
}

std::string XlinksTopic::GetChildDevicePropertiesReadReply(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/properties/read/reply";
}

std::string XlinksTopic::GetChildDevicePropertiesWriteReply(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/properties/write/reply";
}

std::string XlinksTopic::GetChildDevicePropertiesRead(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/properties/read";
}

std::string XlinksTopic::GetChildDevicePropertiesWrite(const std::string& childId) const {
  return m_prefix + "/child/" + childId + "/properties/write";
}

std::string XlinksTopic::GetChildDevicePropertiesReadWildcard() const {
  return m_prefix + "/child/+/properties/read";
}

std::string XlinksTopic::GetChildDevicePropertiesWriteWildcard() const {
  return m_prefix + "/child/+/properties/write";
}

// === Topic 解析 ===

bool XlinksTopic::IsChildDeviceTopic(const std::string& topic) const {
  std::string childPrefix = m_prefix + "/child/";
  return topic.find(childPrefix) == 0;
}

std::string XlinksTopic::ExtractChildDeviceId(const std::string& topic) const {
  std::string childPrefix = m_prefix + "/child/";
  
  if (topic.find(childPrefix) != 0) {
    return "";
  }
  
  size_t start = childPrefix.length();
  size_t end = topic.find('/', start);
  
  if (end == std::string::npos) {
    return topic.substr(start);
  }
  
  return topic.substr(start, end - start);
}

}  // namespace xboard
}  // namespace xbrother
