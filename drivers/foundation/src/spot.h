#pragma once

#include <thread>

#include "spot_parse.h"
#include "spot_value.h"

class Spot {
  public:
  uint32_t id;  //  测点序号
  std::string resource_id;
  std::string name;
  XbrotherSpotType spot_type;
  XbrotherValueType value_type;
  std::shared_ptr<ISpotParser> spot_parser_;
  uint32_t command_id;
  bool isDisplay;

  //缺解析所需参数，偏移量、长度、等。
  int bitOffset_ = 0;                     //这个是Excel上配置出来的参数
  int bitSize_ = 0;                       // 0 代表无Bit掩码
  drivers::codec::CodecParam code_param;  //!!注意，code_param的偏移量参数不是Excel上配置的
  /***********************/
  SpotValue spot_value_;
  bool can_publish_;
};