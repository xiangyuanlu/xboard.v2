#pragma once

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

#define BNORTH_SPOTVALUE_INIT "-"
#define BNORTH_SPOTVALUE_DELETED "d"
#define BNORTH_SPOTALARM_INIT 0

struct BSpotValue {
  SpotValue spotValue;  //值结构
  int alarmLevel;       //告警等级
};

//测点信息是一个字符串信息数组和测点值指针
struct SpotResource {
  std::vector<std::string> spotMessage;      //测点信息
  std::shared_ptr<BSpotValue> spotValuePtr;  //测点值
};

}  // namespace xboard
}  // namespace xbrother