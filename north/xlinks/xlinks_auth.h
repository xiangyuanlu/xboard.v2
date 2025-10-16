#pragma once

#include <string>
#include <cstdint>

namespace xbrother {
namespace xboard {

/**
 * @brief JetLinks 认证工具类
 * 
 * 实现 JetLinks MQTT 认证机制：
 * - Username: secureId|timestamp
 * - Password: md5(secureId|timestamp|secureKey)
 */
class XlinksAuth {
 public:
  /**
   * @brief 获取当前时间戳（毫秒）
   * @return 当前时间戳（毫秒）
   */
  static uint64_t GetCurrentTimeMillis();
  
  /**
   * @brief 生成 JetLinks 认证用户名
   * @param secureId 安全ID
   * @param timestamp 时间戳（毫秒）
   * @return 用户名字符串: "secureId|timestamp"
   */
  static std::string GenerateUsername(const std::string& secureId, uint64_t timestamp);
  
  /**
   * @brief 生成 JetLinks 认证密码
   * @param secureId 安全ID
   * @param timestamp 时间戳（毫秒）
   * @param secureKey 安全密钥
   * @return 密码字符串: md5(secureId|timestamp|secureKey)
   */
  static std::string GeneratePassword(const std::string& secureId, 
                                       uint64_t timestamp,
                                       const std::string& secureKey);
  
  /**
   * @brief 验证时间戳是否有效（允许5分钟误差）
   * @param timestamp 时间戳（毫秒）
   * @return true 有效，false 无效
   */
  static bool ValidateTimestamp(uint64_t timestamp);
  
  /**
   * @brief 计算字符串的 MD5 哈希值
   * @param data 输入字符串
   * @return MD5 哈希值（32位小写十六进制）
   */
  static std::string MD5(const std::string& data);

 private:
  XlinksAuth() = delete;  // 禁止实例化
};

}  // namespace xboard
}  // namespace xbrother

