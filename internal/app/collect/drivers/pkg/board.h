#pragma once

#include <list>
#include <thread>

#include "boarddef/board_info.h"
#include "command.h"
#include "error/error_code.h"

class Board
{
public:
  std::shared_ptr<BoardInfo> board_info_;
  bool is_capture_packet_;
  uint8_t retry_times_; // 重试次数

  std::list<std::shared_ptr<Spot>> read_spots_;
  std::list<std::shared_ptr<Spot>> write_spots_;
  std::list<std::shared_ptr<Command>> read_commands_;
  std::list<std::shared_ptr<Command>> write_commands_;
};