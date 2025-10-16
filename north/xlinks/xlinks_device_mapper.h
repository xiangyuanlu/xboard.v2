#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <vector>

namespace xbrother {
namespace xboard {

/**
 * @brief 设备ID映射管理器（单例模式）
 * 
 * 负责管理 resource_id（内部ID）到 device_id（外部ID）的映射关系
 * 
 * 使用场景：
 * - resource_id: 内部资源编号，如 "0_1"（采集点ID）
 * - device_id: 外部设备编号，如 "PLC_001"（实际设备名称）
 * 
 * 特性：
 * - 线程安全
 * - 单例模式
 * - 自动记录映射关系
 */
class XlinksDeviceMapper {
 public:
  // 获取单例实例
  static XlinksDeviceMapper& GetInstance() {
    static XlinksDeviceMapper instance;
    return instance;
  }
  
  // 禁止拷贝和赋值
  XlinksDeviceMapper(const XlinksDeviceMapper&) = delete;
  XlinksDeviceMapper& operator=(const XlinksDeviceMapper&) = delete;
  
  /**
   * @brief 添加或更新映射关系
   * @param resource_id 内部资源ID
   * @param device_id 外部设备ID
   */
  void AddMapping(const std::string& resource_id, const std::string& device_id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_mapping[resource_id] = device_id;
  }
  
  /**
   * @brief 获取设备ID
   * @param resource_id 内部资源ID
   * @return 外部设备ID，如果不存在则返回 resource_id 本身
   */
  std::string GetDeviceId(const std::string& resource_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_mapping.find(resource_id);
    if (it != m_mapping.end()) {
      return it->second;
    }
    
    // 如果没有映射，返回 resource_id 本身
    return resource_id;
  }
  
  /**
   * @brief 检查映射是否存在
   * @param resource_id 内部资源ID
   * @return true 存在，false 不存在
   */
  bool HasMapping(const std::string& resource_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_mapping.find(resource_id) != m_mapping.end();
  }
  
  /**
   * @brief 获取所有设备ID列表
   * @return 所有已映射的设备ID
   */
  std::vector<std::string> GetAllDeviceIds() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<std::string> deviceIds;
    deviceIds.reserve(m_mapping.size());
    
    for (const auto& pair : m_mapping) {
      deviceIds.push_back(pair.second);  // 收集所有 device_id
    }
    
    return deviceIds;
  }
  
  /**
   * @brief 获取映射数量
   * @return 映射关系数量
   */
  size_t GetMappingCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_mapping.size();
  }
  
  /**
   * @brief 清空所有映射关系
   */
  void Clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_mapping.clear();
  }
  
 private:
  XlinksDeviceMapper() = default;
  ~XlinksDeviceMapper() = default;
  
  mutable std::mutex m_mutex;  // 线程安全锁
  std::unordered_map<std::string, std::string> m_mapping;  // resource_id -> device_id
};

}  // namespace xboard
}  // namespace xbrother
