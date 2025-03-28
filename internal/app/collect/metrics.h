#pragma once

#include <prometheus/gauge.h>
#include <prometheus/registry.h>

#include <map>
#include <string>
#include <vector>

class HierarchicalDeviceMonitor {
 private:
  std::shared_ptr<prometheus::Registry> registry_;
  prometheus::Family<prometheus::Gauge>& gauge_family_;

  // 设备树结构
  struct DeviceNode {
    std::vector<std::string> orders_;
    std::map<std::string, prometheus::Gauge*> metrics__;
  };
  std::map<std::string, DeviceNode> board_;

 public:
  HierarchicalDeviceMonitor()
      : registry_(std::make_shared<prometheus::Registry>()),
        gauge_family_(prometheus::BuildGauge()
                          .Name("hierarchical_device_stats")
                          .Help("device-orders metrics_")
                          .Register(*registry_)) {}

  // 注册子命令
  void registerDeviceOrder(const std::string& device_id,
                           const std::string& order_id);
  // 更新设备指标
  void updateDeviceMetric(const std::string& device_id,
                          const std::string& metric_name, double value);

  // 更新子设备指标
  void updateDeviceOrderMetric(const std::string& device_id,
                               const std::string& order_id,
                               const std::string& metric_name, double value);

  // 获取注册表
  std::shared_ptr<prometheus::Registry> getRegistry();
};
