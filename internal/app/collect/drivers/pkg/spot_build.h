#pragma once

#include "spot.h"

class SpotBuilderHelper {
  static int BuildSpot(
      std::map<string, string>,
      std::shared_ptr<Spot>
          spot);  // 构建测点基本信息，解析函数，转换函数，以及测点解析所需参数
};