#pragma once
#include <string>

#include "internal/app/event/event_struct.h"
namespace xbrother {
namespace xboard {

// struct TSignalMeasurementID {
//   std::string ID;  //监控点ID
//   int signalNum;   //同设备类型监控点顺序号
// };

struct StorageRule {
  std::string reId;            //测点id
  std::string ruleId;          //规则id
  std::string option;          //模板选型
  int type;                    //数据类型
  float absoluteVal;           //绝对值阈值
  float percentVal;            //百分比阈值
  float intervalVal;           //存储时间间隔（单位：分钟）
  std::string storageReftime;  //存储参考时间  YYYY-MM-DD hh:mm:ss
};

class StorageDataConvert {
 public:
  StorageDataConvert();
  ~StorageDataConvert();

 public:
  //告警规则转换(广东电信)
  static void Storage2Json(const StorageRule &objRule, std::string &strRule);
  static void Json2Storage(const std::string &strRule, StorageRule &objRule);

  //平台告警信息与第三方告警信息的转换(广东电信)
  // static void Event2Alarm(const EventInfo &event, TelcomAlarm &alarm);
  // static void Alarm2Event(const TelcomAlarm &alarm, EventInfo &event);
};

}  // namespace xboard
}  // namespace xbrother