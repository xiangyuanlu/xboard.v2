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

struct CapCmdConfig {
  int port_;
  int duration_;
  int file_size_;
  int only_abnormal_;
  int recycle_capture_;
  int mode_;
  int status_;
  std::string res_id_;
  std::string ip_addr_;
  std::string file_path_;
  std::string commands_;
  CapCmdConfig() {
    file_size_ = 20;
    only_abnormal_ = 0;
    recycle_capture_ = 0;
    mode_ = 0;
    status_ = 0;
  }
};