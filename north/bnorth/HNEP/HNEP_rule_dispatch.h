#pragma once
#include <string>

#include "HNEP_define.h"
#include "alarm/b_alarm_data_convert.h"
#include "resource/resource_container.h"
#include "storage/b_storage_data_convert.h"

namespace xbrother {
namespace xboard {

class HNEPContext;

struct HNEPResourceData {
  std::string deviceID;    //设备ID
  std::string deviceName;  //设备名称
  std::string resourceID;  //平台测点ID
  SpotAttr spotAttr;
};

struct HNEPSpotData : IAllResourceContainer<SpotAttr, DeviceAttr> {
  //直接实现加载部分测点的方法，以记录加载失败的测点
  // std::vector<std::pair<DeviceAttr, SpotAttr>> vecSpot;
  std::string strAlarmRule;
  std::string strStorageRule;
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>> &nodes) final;
};

class HNEPRuleDispatch {
 public:
  HNEPRuleDispatch() = default;
  ~HNEPRuleDispatch() = default;

 public:
  int Init(HNEPContext *context);
  int ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots);

  void ClearRule();

  void FinishParse(size_t count);

 public:
  static void Resource2AlarmRule(const HNEPResourceData &hnepData, BAlarmRule &objRule);
  static void Resource2StorageRule(const HNEPResourceData &hnepData, BStorageRule &objRule);

 private:
  HNEPContext *m_context;
};

}  // namespace xboard
}  // namespace xbrother