#pragma once

#include <thread>
#include <variant>

#include "spot_parse.h"
#include "spot_value.h"

class Spot {
 public:
  uint32_t id;  //  测点序号
  std::string standard_id;
  std::string resource_id;
  std::string product_id;
  std::string xblink_id;
  std::string name;
  XbrotherSpotType spot_type;
  XbrotherValueType value_type;
  std::shared_ptr<ISpotParser> spot_parser_;
  //状态映射
  std::unordered_map<std::string, int> stsMapper_;
  uint32_t command_id;
  bool isDisplay;
  uint64_t data_ms = 0;  //数据时间
  std::mutex mtxVal_;
  std::variant<int64_t, double, std::string> lastValue_ = "-";
  uint64_t last_collect_time = 0; //采集时间
  // SpotValue spot_value_;
  bool can_publish_;
  virtual ~Spot() = default;
};

class virtual_spot : public Spot {
 public:
  float lower = 0.000000;
  float upper = 100.000000;
};