#pragma once
#include <string>

#define CN_MAX_SUB_NUM    (100)

struct SubstituteConfig {
  bool substitute_switch_;        //开关状态
  uint16_t substitute_quality_;        //取代质量
  uint64_t substitute_time_;           //取代时间
  std::string board_id_;               //设备ID
  std::string spot_id_;                //测点ID
  std::string substitute_value_;       //取代值
  std::string substitute_source_;       //取代源
  SubstituteConfig() {
    substitute_switch_ = false;
    substitute_quality_ = 0;
    substitute_time_ = 0;
    board_id_ = "";
    spot_id_ = "";
    substitute_value_ = "";
    substitute_source_ = "";
  }
};