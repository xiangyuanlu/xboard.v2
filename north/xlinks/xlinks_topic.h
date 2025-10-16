#pragma once

#include <string>
#include "xlinks_config.h"

namespace xbrother {
namespace xboard {

/**
 * @brief xlinks Topic 管理器
 * 
 * 负责生成和解析所有 MQTT Topic，采用标准 JetLinks 格式：
 * /{productId}/{deviceId}/...
 */
class XlinksTopic {
 public:
  explicit XlinksTopic(const TopicConfig& config);
  
  // 更新配置
  void UpdateConfig(const TopicConfig& config);
  TopicConfig GetConfig() const { return m_config; }
  
  // === 网关 Topic（采集器） ===
  
  // 上行 Topic（设备 → 平台）
  std::string GetGatewayOnline() const;                    // 上线
  std::string GetGatewayOffline() const;                   // 离线
  std::string GetGatewayPropertiesReport() const;          // 属性上报
  std::string GetGatewayPropertiesReadReply() const;       // 属性读取回复
  std::string GetGatewayPropertiesWriteReply() const;      // 属性写入回复
  std::string GetGatewayStateCheckReply() const;           // 状态检查回复
  std::string GetGatewayEvent(const std::string& eventId) const;  // 事件上报
  
  // 下行 Topic（平台 → 设备）
  std::string GetGatewayPropertiesRead() const;            // 属性读取
  std::string GetGatewayPropertiesWrite() const;           // 属性写入
  std::string GetGatewayFunctionInvoke() const;            // 功能调用
  std::string GetGatewayStateCheck() const;                // 状态检查
  
  // === 子设备 Topic ===
  
  // 上行 Topic（设备 → 平台）
  std::string GetChildDeviceConnected(const std::string& childId) const;      // 子设备上线
  std::string GetChildDeviceDisconnect(const std::string& childId) const;     // 子设备离线
  std::string GetChildDevicePropertiesReport(const std::string& childId) const;  // 子设备属性上报
  std::string GetChildDevicePropertiesReadReply(const std::string& childId) const;  // 子设备属性读取回复
  std::string GetChildDevicePropertiesWriteReply(const std::string& childId) const; // 子设备属性写入回复
  
  // 下行 Topic（平台 → 设备）
  std::string GetChildDevicePropertiesRead(const std::string& childId) const;  // 子设备属性读取
  std::string GetChildDevicePropertiesWrite(const std::string& childId) const; // 子设备属性写入
  
  // 通配符 Topic（用于订阅）
  std::string GetChildDevicePropertiesReadWildcard() const;   // 所有子设备的属性读取
  std::string GetChildDevicePropertiesWriteWildcard() const;  // 所有子设备的属性写入
  
  // === Topic 解析 ===
  
  // 判断是否为子设备 Topic
  bool IsChildDeviceTopic(const std::string& topic) const;
  
  // 从 Topic 中提取子设备 ID
  std::string ExtractChildDeviceId(const std::string& topic) const;
  
 private:
  TopicConfig m_config;
  
  // 缓存的 Topic 前缀（提高性能）
  std::string m_prefix;
  
  // 更新内部缓存
  void UpdateInternalCache();
};

}  // namespace xboard
}  // namespace xbrother
