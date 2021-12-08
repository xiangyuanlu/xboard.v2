#pragma once
#include <thread>

#include "spot.h"

enum CommandType { WriteCommand = 0, ReadCommand = 0 };

class Command {
 public:
  uint32_t id_;
  CommandType command_type_;  // 命令类型

  std::shared_ptr<PacketBase> request_;

  std::shared_ptr<PacketBase> response_;

  uint32_t priority_;
  uint64_t last_collect_timestamp_;
  std::vector<std::shared_ptr<Spot>> spots_;

  /**************自监控及调试信息*****************/
  uint32_t collect_total_;
  uint32_t collect_success_;

  CommandInfo(){};
};