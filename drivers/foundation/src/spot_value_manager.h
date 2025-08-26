

#pragma once

#include <functional>
#include <list>
#include <memory>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "spot_value.h"

using SpotChangedHandler = std::function<void(const SpotValue& brd, const std::vector<SpotValue>& spots)>;
class SpotValueManager {
 public:
  int AddValue(const SpotValue& boardVal, const std::vector<SpotValue>& valList,
               bool isContorl = true);
  int AddMetric(const BoardMetric& boardMetric,
                const std::vector<OrderMetric>& orderMeticList);
  int AddMetric(const BoardMetric& boardMetric, const OrderMetric& orderMetic);
  int AddSpotChangedHandler(SpotChangedHandler handler);
  int RemoveValue(const std::string& resourceId);
  int RemoveMetric(const std::string& resourceId);

  int GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values);
  int GetMetric(const std::string& id, BoardMetric& boardMetric,
                std::vector<OrderMetric>& orderMeticList);
  int GetMetric(const std::string& id, uint32_t order_id,
                BoardMetric& boardMetric, OrderMetric& orderMetic);

 private:
  SpotChangedHandler spotChangedHandler_;
  std::shared_mutex mtxValMap;
  std::unordered_map<std::string, SpotValue> spotValMap;
  // boardid -----<board----order>,查询O(1)
  std::unordered_map<std::string,
                     std::pair<BoardMetric, std::vector<OrderMetric>>>
      metricMap;
  std::unique_ptr<std::thread> metriToDiskTh;

 private:
  SpotValueManager();

  ~SpotValueManager();

  SpotValueManager(const SpotValueManager&) = delete;

  SpotValueManager& operator=(const SpotValueManager&) = delete;

 public:
  static SpotValueManager& Instance() {
    static SpotValueManager mgr;
    return mgr;
  }
};

class MetricManager {
 public:
  int AddMetric(const BoardMetric& boardMetric,
                const std::vector<OrderMetric>& orderMeticList);
  int AddMetric(const BoardMetric& boardMetric, const OrderMetric& orderMetic);
  int RemoveMetric(const std::string& resourceId);
  int GetMetric(const std::string& id, BoardMetric& boardMetric,
                std::vector<OrderMetric>& orderMeticList);
  int GetMetric(const std::string& id, uint32_t order_id,
                BoardMetric& boardMetric, OrderMetric& orderMetic);

 private:
  std::shared_mutex mtxValMap;
  // boardid -----<board----order>,查询O(1)
  std::unordered_map<std::string,
                     std::pair<BoardMetric, std::vector<OrderMetric>>>
      metricMap;
  std::unique_ptr<std::thread> metriToDiskTh;

 private:
  MetricManager();

  ~MetricManager();

  MetricManager(const SpotValueManager&) = delete;

  MetricManager& operator=(const SpotValueManager&) = delete;

 public:
  static MetricManager& Instance() {
    static MetricManager mgr;
    return mgr;
  }
};