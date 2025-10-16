#pragma once

#include <string>

namespace xbrother {
namespace xboard {

// Topic 配置结构
struct TopicConfig {
  std::string productId;  // 产品ID，如 "jetlinks_gateway"
  std::string deviceId;   // 设备ID，如 "gateway001"
  
  TopicConfig() : productId("jetlinks_gateway"), deviceId("") {}
  
  // 获取 Topic 前缀
  std::string GetTopicPrefix() const {
    return "/" + productId + "/" + deviceId;
  }
};

}  // namespace xboard
}  // namespace xbrother
