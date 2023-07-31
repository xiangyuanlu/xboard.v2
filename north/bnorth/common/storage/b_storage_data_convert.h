#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "internal/app/event/event_struct.h"
#include "src/b_define.h"
namespace xbrother {
namespace xboard {

struct BStorageRule {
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
  std::string SPNum;
  std::string deviceName;
  std::string deviceId;
};

class StorageDataConvert {
 public:
  StorageDataConvert() = default;
  ~StorageDataConvert() = default;

 public:
  static void BStorageRule2Json(const BStorageRule &objRule, std::string &strRule);
  static void Json2BStorageRule(const std::string &strRule, BStorageRule &objRule);
  static void BitchBStorage2Json(const BStorageRule &objRule, nlohmann::json &ruleMap);
};

class CTCCStorageDataConvert {
 public:
  CTCCStorageDataConvert() = default;
  ~CTCCStorageDataConvert() = default;
  static void ResourceData2StorageRule(const ResourceData &objRule, BStorageRule &storageRule);
  // static void BitchResourceDate2Json(const ResourceData &resourceData, nlohmann::json &ruleMap);
};
}  // namespace xboard
}  // namespace xbrother