#pragma once

#include "spot.h"
#include <thread>
#include <unordered_map>
#include <vector>

class SpotBuilderHelper
{
public:
  // 构建测点基本信息，解析函数，转换函数，以及测点解析所需参数
  static int BuildSpot(std::vector<std::string> &sportInfo, std::unordered_map<std::string, int> &readH,
                       std::shared_ptr<Spot> spot)
  {

    spot->id = 1; //  测点序号
    spot->resource_id = "";
    spot->name = "";
    spot->spot_type;
    spot->value_type;
    spot->isDisplay;
    spot->can_publish_;
    spot->spot_parser_ = make_shared<BinarySpotParser>();
    return 0;
  };
};