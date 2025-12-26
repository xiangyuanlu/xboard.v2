#include "metrics.h"

// 注册子命令
void HierarchicalDeviceMonitor::registerDeviceOrder(
    const std::string& device_id, const std::string& order_id) {
  board_[device_id].orders_.push_back(order_id);
}

// 更新设备指标
void HierarchicalDeviceMonitor::updateDeviceMetric(
    const std::string& device_id, const std::string& metric_name,
    double value) {
  auto key = std::make_pair(device_id, metric_name);
  if (board_[device_id].metrics_.find(metric_name) ==
      board_[device_id].metrics_.end()) {
    board_[device_id].metrics_[metric_name] = &gauge_family_.Add(
        {{"device", device_id}, {"order", ""}, {"metric", metric_name}});
  }
  board_[device_id].metrics_[metric_name]->Set(value);
}

// 更新子设备指标
void HierarchicalDeviceMonitor::updateDeviceOrderMetric(
    const std::string& device_id, const std::string& order_id,
    const std::string& metric_name, double value) {
  auto key = std::make_tuple(device_id, order_id, metric_name);
  auto& metric = gauge_family_.Add(
      {{"device", device_id}, {"orders", order_id}, {"metric", metric_name}});
  metric.Set(value);
}

// 获取注册表
std::shared_ptr<prometheus::Registry> HierarchicalDeviceMonitor::getRegistry() {
  return registry_;
}