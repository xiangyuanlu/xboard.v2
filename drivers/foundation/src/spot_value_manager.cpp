#include <spot_value_manager.h>

#include <cstring>
SpotValueManager::SpotValueManager() {}

SpotValueManager::~SpotValueManager() {}

int SpotValueManager::AddValue(const SpotValue& boardVal,
                               const std::vector<SpotValue>& valList,
                               bool isContorl) {
  // if (valList.size() < 1) return 0;
  if (spotChangedHandler_ != nullptr && isContorl) {
    spotChangedHandler_(boardVal, valList);
  }
  std::unique_lock<std::shared_mutex> lock(mtxValMap);

  for (auto& sv : valList) {
    spotValMap[sv.resource_id] = sv;
  }
  spotValMap[boardVal.resource_id] = boardVal;

  return 0;
}

int SpotValueManager::AddMetric(
    const BoardMetric& boardMetric,
    const std::vector<OrderMetric>& orderMeticList) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);
  metricMap[boardMetric.resource_id_].first = boardMetric;
  metricMap[boardMetric.resource_id_].second = orderMeticList;
  return 0;
}

int SpotValueManager::AddMetric(const BoardMetric& boardMetric,
                                const OrderMetric& orderMetic) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);
  metricMap[boardMetric.resource_id_].first.resource_id_ =
      boardMetric.resource_id_;
  if (metricMap[boardMetric.resource_id_].first.sum_count_ !=
      boardMetric.sum_count_) {
    metricMap[boardMetric.resource_id_].first.sum_count_ =
        boardMetric.sum_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.bits_error_count_ !=
      boardMetric.bits_error_count_) {
    metricMap[boardMetric.resource_id_].first.check_error_count_ =
        boardMetric.check_error_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.no_response_count_ !=
      boardMetric.no_response_count_) {
    metricMap[boardMetric.resource_id_].first.not_enough_count_ =
        boardMetric.not_enough_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.other_error_count_ !=
      boardMetric.other_error_count_) {
    metricMap[boardMetric.resource_id_].first.other_error_count_ =
        boardMetric.other_error_count_;
  }

  auto& list = metricMap[boardMetric.resource_id_].second;
  uint32_t id = orderMetic.id_;
  auto it = std::find_if(
      list.begin(), list.end(),
      [id](const OrderMetric& metric) -> bool { return metric.id_ == id; });
  if (it != list.end()) {
    if (it->decs_ != orderMetic.decs_) {
      it->decs_ = orderMetic.decs_;
    }
    if (it->sum_count_ != orderMetic.sum_count_) {
      it->sum_count_ = orderMetic.sum_count_;
    }
    if (it->no_response_count_ != orderMetic.no_response_count_) {
      it->no_response_count_ = orderMetic.no_response_count_;
    }
    if (it->check_error_count_ != orderMetic.check_error_count_) {
      it->check_error_count_ = orderMetic.check_error_count_;
    }
    if (it->not_enough_count_ != orderMetic.not_enough_count_) {
      it->not_enough_count_ = orderMetic.not_enough_count_;
    }
    if (it->bits_error_count_ != orderMetic.bits_error_count_) {
      it->bits_error_count_ = orderMetic.bits_error_count_;
    }
    if (it->other_error_count_ != orderMetic.other_error_count_) {
      it->other_error_count_ = orderMetic.other_error_count_;
    }
    if (it->max_send_interval_ != orderMetic.max_send_interval_) {
      it->max_send_interval_ = orderMetic.max_send_interval_;
    }
    if (it->average_send_interval_ != orderMetic.average_send_interval_) {
      it->average_send_interval_ = orderMetic.average_send_interval_;
    }
    if (it->min_send_interval_ != orderMetic.min_send_interval_) {
      it->min_send_interval_ = orderMetic.min_send_interval_;
    }
    if (it->last_collect_time_ != orderMetic.last_collect_time_) {
      it->last_collect_time_ = orderMetic.last_collect_time_;
    }
  } else {
    list.push_back(orderMetic);
  }

  return 0;
}

int SpotValueManager::AddSpotChangedHandler(SpotChangedHandler handler) {
  spotChangedHandler_ = handler;

  return 0;
}
int SpotValueManager::RemoveValue(const std::string& resourceId) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);

  for (auto it = spotValMap.begin(); it != spotValMap.end();) {
    if (std::strncmp(it->first.c_str(), resourceId.c_str(), resourceId.size()) == 0) {
      it = spotValMap.erase(it);
    } else {
      ++it;
    }
  }
  return 0;
}

int SpotValueManager::RemoveMetric(const std::string& resourceId) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);
  if (auto it = metricMap.find(resourceId); it != metricMap.end()) {
    it = metricMap.erase(it);
  }
  return 0;
}

int SpotValueManager::GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values) {
  std::shared_lock<std::shared_mutex> lock(mtxValMap);
  values.clear();
  for (const auto& id : ids) {
    if (auto kv = spotValMap.find(id); kv != spotValMap.end()) {
      values.push_back(kv->second);
    }
  }

  return 0;
}

int SpotValueManager::GetMetric(const std::string& id, BoardMetric& boardMetric,
                                std::vector<OrderMetric>& orderMeticList) {
  std::shared_lock<std::shared_mutex> lock(mtxValMap);
  orderMeticList.clear();
  if (auto it = metricMap.find(id); it != metricMap.end()) {
    boardMetric = it->second.first;
    orderMeticList = it->second.second;
  }
  return 0;
}

int SpotValueManager::GetMetric(const std::string& id, uint32_t order_id,
                                BoardMetric& boardMetric,
                                OrderMetric& orderMetic) {
  std::shared_lock<std::shared_mutex> lock(mtxValMap);
  if (auto it = metricMap.find(id); it != metricMap.end()) {
    boardMetric = it->second.first;
    auto& list = it->second.second;
    auto list_it = std::find_if(list.begin(), list.end(),
                                [order_id](const OrderMetric& metric) -> bool {
                                  return metric.id_ == order_id;
                                });
    if (list_it != list.end()) {
      orderMetic = *list_it;
    }
  }
  return 0;
}