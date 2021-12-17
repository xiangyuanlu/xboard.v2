
#pragma once
#include "spot_value.h"
#include <vector>

// 平台提供的数据接收以及数据获取的接口
class IPlatform
{
public:
  virtual bool PushValue(const std::vector<SpotValue> &values) = 0;
  virtual bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;
  // virtual bool PushAlarm(const Alarm &,const spotInfo &)=0; TODO
};
