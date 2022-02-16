#pragma once

#include <board.h>

#include <thread>
#include <unordered_map>
#include <vector>

#include "label.h"
#include "spot.h"
class SpotBuilderHelper {
 public:
  // 构建测点基本信息，解析函数，转换函数，以及测点解析所需参数
  static int BuildSpot(const Board &board, std::vector<std::string> &property,
                       std::unordered_map<std::string, int> &readH, std::shared_ptr<Spot> spot);
};