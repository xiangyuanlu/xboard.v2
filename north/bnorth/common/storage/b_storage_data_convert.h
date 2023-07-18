#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "internal/app/event/event_struct.h"
#include "src/b_define.h"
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
  std::string SUID;
  std::string SPName;
  std::string SPID;
  std::string deviceName;
  std::string deviceId;
};

class StorageDataConvert {
 public:
  StorageDataConvert();
  ~StorageDataConvert();

 public:
  static void ResourceData2StorageRule(const ResourceData &objRule, StorageRule &storageRule);
  static void Storage2Json(const StorageRule &objRule, std::string &strRule);
  static void Resource2JRules(const ResourceData &resourceData,
                              std::vector<std::pair<std::string, std::string>> &rules);
  static void Json2Storage(const std::string &strRule, StorageRule &objRule);
};

}  // namespace xboard
}  // namespace xbrother