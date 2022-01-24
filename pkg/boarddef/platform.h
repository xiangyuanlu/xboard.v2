#pragma once

#include <vector>

#ifdef CAKE_INCLUDE_BOARD_INFO
#include "spot_value.h"
#else
#include "pkg/boarddef/spot_value.h"
#endif

//平台提供给Agent的回调接口
class ISouthPlatform {
  public:
  // Agent推送数据给平台
  virtual bool PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotsValue) = 0;

  // Agent从平台拿数据，比如策略运算Agent通过平台可获取设备的测点数据
  //注：策略APP拆分成策略运算和策略控制，运算以Agent形式挂在采集APP下面，控制以独立APP运行
  virtual bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;

  // virtual bool PushAlarm(const Alarm &alarm) = 0;
};

class INorthPlatform {
	public:
		virtual int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;
		virtual int Control(const std::string &board_id, const std::string &spot_id,
				const std::variant<int64_t, double, std::string> &value) = 0;
};
