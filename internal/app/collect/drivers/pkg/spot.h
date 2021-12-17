#pragma once

#include "../../../../../../drivers/pkg/parsers/codec.h"
#include "../../../../../pkg/boarddef/spot_value.h"
#include "spot_parse.h"
#include <thread>

class Spot
{
public:
  uint32_t id; //  测点序号
  std::string resource_id;
  std::string name;
  XbrotherSpotType spot_type;
  XbrotherValueType value_type;
  std::shared_ptr<ISpotParser> spot_parser_;
  uint32_t command_id;
  bool isDisplay;

  //缺解析所需参数，偏移量、长度、等。
  CodecParam code_param;
  /***********************/
  SpotValue spot_value_;
  bool can_publish_;
};