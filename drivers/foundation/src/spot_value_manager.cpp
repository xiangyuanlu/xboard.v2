#include <spot_value_manager.h>
#include <stdio.h>
#include <unistd.h>

#include <cstring>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

#include "log/log.h"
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

int SpotValueManager::GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values, bool addUnit) {
  std::shared_lock<std::shared_mutex> lock(mtxValMap);
  values.clear();
  for (const auto& id : ids) {
    if (auto kv = spotValMap.find(id); kv != spotValMap.end()) {
      if (auto ku = spotUnitMap.find(id); ku == spotUnitMap.end()) {
        spotUnitMap[id] = "";
      }
      SpotValue spot;
      spot = kv->second;
      if (addUnit) {
        spot.value += std::string(" ")  + spotUnitMap[id];
      }
      values.push_back(spot);
    }
  }

  return 0;
}

int SpotValueManager::SetResourceIdToUnit(const std::string& resource_id, const std::string& unit) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);
  spotUnitMap[resource_id] = unit;
  return 0;
}

MetricManager::MetricManager() {
  const char* fileName = "/xbrother/data/log/metrics.json";
  if (access(fileName, F_OK) == 0) {
    std::ifstream file("/xbrother/data/log/metrics.json");
    if (file.is_open()) {
      nlohmann::json data;
      try {
        file >> data;
        auto& metrics_all = data.at("metrics");
        for (const auto& metric : metrics_all) {
          BoardMetric board;
          std::vector<OrderMetric> orderList;
          board.resource_id_ = metric.at("resource_id_").get<std::string>();
          board.sum_count_ = metric.at("sum_count_");
          board.no_response_count_ =
              metric.at("no_response_count_").get<uint64_t>();
          board.not_enough_count_ =
              metric.at("not_enough_count_").get<uint64_t>();
          board.bits_error_count_ =
              metric.at("bits_error_count_").get<uint64_t>();
          board.other_error_count_ =
              metric.at("other_error_count_").get<uint64_t>();
          board.average_collect_interval_ =
              metric.at("average_collect_interval_").get<uint64_t>();
          board.max_collect_interval_ =
              metric.at("max_collect_interval_").get<uint64_t>();
          board.min_collect_interval_ =
              metric.at("min_collect_interval_").get<uint64_t>();
          board.colloct_whole_times_ =
              metric.at("colloct_whole_times_").get<uint64_t>();
          board.colloct_whole_interval_sum_ =
              metric.at("colloct_whole_interval_sum_").get<uint64_t>();
          board.board_collect_begin_ =
              metric.at("board_collect_begin_").get<uint64_t>();

          auto& order_all = metric.at("order_metrics");
          for (const auto& order : order_all) {
            OrderMetric order_metric;
            order_metric.id_ = order.at("id_").get<uint64_t>();
            order_metric.decs_ = order.at("decs_").get<std::string>();
            order_metric.sum_count_ = order.at("sum_count_").get<uint64_t>();
            order_metric.no_response_count_ =
                order.at("no_response_count_").get<uint64_t>();
            order_metric.not_enough_count_ =
                order.at("not_enough_count_").get<uint64_t>();
            order_metric.bits_error_count_ =
                order.at("bits_error_count_").get<uint64_t>();
            order_metric.other_error_count_ =
                order.at("other_error_count_").get<uint64_t>();
            order_metric.sum_send_interval_ =
                order.at("sum_send_interval_").get<uint64_t>();
            order_metric.last_collect_time_ =
                order.at("last_collect_time_").get<uint64_t>();
            order_metric.max_send_interval_ =
                order.at("max_send_interval_").get<uint64_t>();
            order_metric.average_send_interval_ =
                order.at("average_send_interval_").get<uint64_t>();
            order_metric.min_send_interval_ =
                order.at("min_send_interval_").get<uint64_t>();
            orderList.push_back(order_metric);
          }
          metricMap[board.resource_id_].first = board;
          metricMap[board.resource_id_].second = orderList;
        }
      } catch (...) {
        Error("read metrics json error, metrics.json has been destroyed");
        if (remove(fileName) != 0) {
          Error("fail to rm metrics.json");
        }
      }
    }
  }
}

MetricManager::~MetricManager() {}

int MetricManager::AddMetric(
    const BoardMetric& boardMetric,
    const std::vector<OrderMetric>& orderMeticList) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);
  metricMap[boardMetric.resource_id_].first = boardMetric;
  metricMap[boardMetric.resource_id_].second = orderMeticList;
  return 0;
}

int MetricManager::AddMetric(const BoardMetric& boardMetric,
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
    metricMap[boardMetric.resource_id_].first.bits_error_count_ =
        boardMetric.bits_error_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.no_response_count_ !=
      boardMetric.no_response_count_) {
    metricMap[boardMetric.resource_id_].first.no_response_count_ =
        boardMetric.no_response_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.not_enough_count_ !=
      boardMetric.not_enough_count_) {
    metricMap[boardMetric.resource_id_].first.not_enough_count_ =
        boardMetric.not_enough_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.other_error_count_ !=
      boardMetric.other_error_count_) {
    metricMap[boardMetric.resource_id_].first.other_error_count_ =
        boardMetric.other_error_count_;
  }
  if (metricMap[boardMetric.resource_id_].first.max_collect_interval_ !=
      boardMetric.max_collect_interval_) {
    metricMap[boardMetric.resource_id_].first.max_collect_interval_ =
        boardMetric.max_collect_interval_;
  }
  if (metricMap[boardMetric.resource_id_].first.average_collect_interval_ !=
      boardMetric.average_collect_interval_) {
    metricMap[boardMetric.resource_id_].first.average_collect_interval_ =
        boardMetric.average_collect_interval_;
  }
  if (metricMap[boardMetric.resource_id_].first.min_collect_interval_ !=
      boardMetric.min_collect_interval_) {
    metricMap[boardMetric.resource_id_].first.min_collect_interval_ =
        boardMetric.min_collect_interval_;
  }
  if (metricMap[boardMetric.resource_id_].first.colloct_whole_times_ !=
      boardMetric.colloct_whole_times_) {
    metricMap[boardMetric.resource_id_].first.colloct_whole_times_ =
        boardMetric.colloct_whole_times_;
  }
  if (metricMap[boardMetric.resource_id_].first.colloct_whole_interval_sum_ !=
      boardMetric.colloct_whole_interval_sum_) {
    metricMap[boardMetric.resource_id_].first.colloct_whole_interval_sum_ =
        boardMetric.colloct_whole_interval_sum_;
  }
  if (metricMap[boardMetric.resource_id_].first.board_collect_begin_ !=
      boardMetric.board_collect_begin_) {
    metricMap[boardMetric.resource_id_].first.board_collect_begin_ =
        boardMetric.board_collect_begin_;
  }

  auto& list = metricMap[boardMetric.resource_id_].second;
  uint32_t id = orderMetic.id_;
  auto it = std::find_if(
      list.begin(), list.end(),
      [id](const OrderMetric& metric) -> bool { return metric.id_ == id; });
  if (it != list.end() && id != -1) {
    if (it->decs_ != orderMetic.decs_) {
      it->decs_ = orderMetic.decs_;
    }
    if (it->sum_count_ != orderMetic.sum_count_) {
      it->sum_count_ = orderMetic.sum_count_;
    }
    if (it->no_response_count_ != orderMetic.no_response_count_) {
      it->no_response_count_ = orderMetic.no_response_count_;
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
  } else if (id != -1) {
    list.push_back(orderMetic);
  }
  if (metriToDiskTh == nullptr) {
    metriToDiskTh = std::make_unique<std::thread>([&]() {
      while (true) {
        std::this_thread::sleep_for(std::chrono::hours(1));
        try {
          if (access("/xbrother/data/log", F_OK) == 0) {
            std::string file_path = "/xbrother/data/log/metrics.json";
            std::ofstream file(file_path, std::ios::trunc);
            if (file) {
              nlohmann::json js;
              nlohmann::json metrics_all = nlohmann::json::array();
              std::unique_lock<std::shared_mutex> lock(mtxValMap);
              for (auto& pair : metricMap) {
                nlohmann::json board_metrics;
                board_metrics["resource_id_"] = pair.second.first.resource_id_;
                board_metrics["sum_count_"] = pair.second.first.sum_count_;
                board_metrics["no_response_count_"] =
                    pair.second.first.no_response_count_;
                board_metrics["not_enough_count_"] =
                    pair.second.first.not_enough_count_;
                board_metrics["bits_error_count_"] =
                    pair.second.first.bits_error_count_;
                board_metrics["other_error_count_"] =
                    pair.second.first.other_error_count_;
                board_metrics["average_collect_interval_"] =
                    pair.second.first.average_collect_interval_;
                board_metrics["max_collect_interval_"] =
                    pair.second.first.max_collect_interval_;
                board_metrics["min_collect_interval_"] =
                    pair.second.first.min_collect_interval_;
                board_metrics["colloct_whole_times_"] =
                    pair.second.first.colloct_whole_times_;
                board_metrics["colloct_whole_interval_sum_"] =
                    pair.second.first.colloct_whole_interval_sum_;
                board_metrics["board_collect_begin_"] =
                    pair.second.first.board_collect_begin_;

                nlohmann::json order_metrics = nlohmann::json::array();
                for (auto& metric : pair.second.second) {
                  nlohmann::json metric_js;
                  metric_js["id_"] = metric.id_;
                  metric_js["decs_"] = metric.decs_;
                  metric_js["sum_count_"] = metric.sum_count_;
                  metric_js["no_response_count_"] = metric.no_response_count_;
                  metric_js["not_enough_count_"] = metric.not_enough_count_;
                  metric_js["bits_error_count_"] = metric.bits_error_count_;
                  metric_js["other_error_count_"] = metric.other_error_count_;
                  metric_js["sum_send_interval_"] = metric.sum_send_interval_;
                  metric_js["last_collect_time_"] = metric.last_collect_time_;
                  metric_js["max_send_interval_"] = metric.max_send_interval_;
                  metric_js["average_send_interval_"] =
                      metric.average_send_interval_;
                  metric_js["min_send_interval_"] = metric.min_send_interval_;
                  order_metrics.push_back(metric_js);
                }
                board_metrics["order_metrics"] = order_metrics;
                metrics_all.push_back(board_metrics);
              }
              js["metrics"] = metrics_all;
              file << js;
            }
          }
        } catch (...) {
          Error("save metrics snapshot error");
        }
      }
    });
    metriToDiskTh->detach();
  }
  return 0;
}

int MetricManager::RemoveMetric(const std::string& resourceId) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);
  if (auto it = metricMap.find(resourceId); it != metricMap.end()) {
    it = metricMap.erase(it);
  }
  return 0;
}

int MetricManager::GetMetric(const std::string& id, BoardMetric& boardMetric,
                                std::vector<OrderMetric>& orderMeticList) {
  std::shared_lock<std::shared_mutex> lock(mtxValMap);
  orderMeticList.clear();
  if (auto it = metricMap.find(id); it != metricMap.end()) {
    boardMetric = it->second.first;
    orderMeticList = it->second.second;
  }
  return 0;
}

int MetricManager::GetMetric(const std::string& id, uint32_t order_id,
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