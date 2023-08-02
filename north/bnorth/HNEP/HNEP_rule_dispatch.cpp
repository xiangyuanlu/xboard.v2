#include "HNEP_rule_dispatch.h"

#include <nlohmann/json.hpp>
namespace xbrother {
namespace xboard {

bool HNEPSpotData::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>> &nodes) {
  nlohmann::json alarmJs;
  nlohmann::json storageJs;
  for (auto &deviceSpotIt : nodes) {
    for (auto &spotIt : deviceSpotIt.second.spotProxys) {
      HNEPResourceData spotData;
      BAlarmRule alarmRule;
      BStorageRule stoargeRule;
      spotData.deviceID = deviceSpotIt.first;
      spotData.deviceName = deviceSpotIt.second.deviceData.DeviceName;
      spotData.resourceID = spotIt.second.resourceID;
      spotData.spotAttr = spotIt.second.spotData.spotMessage;
      HNEPRuleDispatch::Resource2AlarmRule(spotData, alarmRule);
      HNEPRuleDispatch::Resource2StorageRule(spotData, stoargeRule);
      AlarmDataConvert::BitchBAlarmRule2Json(alarmRule, alarmJs);
      StorageDataConvert::BitchBStorage2Json(stoargeRule, storageJs);
    }
  }
  strAlarmRule = alarmJs.dump();
  strStorageRule = storageJs.dump();
  return true;
}

int HNEPRuleDispatch::Init(HNEPContext *context) {
  m_context = context;
  return 0;
}
int HNEPRuleDispatch::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) { return 0; }

void HNEPRuleDispatch::ClearRule() {}

void HNEPRuleDispatch::FinishParse(size_t count) {
  HNEPSpotData data;
  m_context->resourceMgr->GetAllResource(data);
  m_context->alarmMgr->BatchAddRule(data.strAlarmRule);
  m_context->storageMgr->BatchAddStorage(data.strStorageRule);
}

void HNEPRuleDispatch::Resource2AlarmRule(const HNEPResourceData &hnepData, BAlarmRule &objRule) {
  objRule.alarmLevel = int(hnepData.spotAttr.AlarmLevel);
  objRule.alarmOperator = hnepData.spotAttr.Operator;
  objRule.alarmthreshold = atof(hnepData.spotAttr.AlarmThreshold.c_str());
  objRule.alarmType = "Threshold";
  objRule.desc = hnepData.spotAttr.SignalName;
  objRule.endDelay = hnepData.spotAttr.EndDelay;
  objRule.hysteresis = atof(hnepData.spotAttr.Hysteresis.c_str());
  objRule.name = hnepData.spotAttr.SignalName;
  objRule.option = hnepData.spotAttr.OptionID;
  AlarmDataConvert::GetContraryOpString(objRule.alarmOperator, objRule.recoverOperator);
  objRule.recovethreshold = objRule.alarmthreshold;
  objRule.ruleId =
      hnepData.deviceID + "-" + hnepData.spotAttr.SignalID + "-" + std::to_string(hnepData.spotAttr.SignalNumber);
  objRule.startDelay = hnepData.spotAttr.StartDelay;
}

void HNEPRuleDispatch::Resource2StorageRule(const HNEPResourceData &hnepData, BStorageRule &objRule) {
  objRule.absoluteVal = atof(hnepData.spotAttr.AbsoluteVal.c_str());
  objRule.deviceId = hnepData.deviceID;
  objRule.deviceName = hnepData.deviceName;
  objRule.intervalVal = hnepData.spotAttr.Period;
  objRule.option = hnepData.spotAttr.OptionID;
  objRule.percentVal = atof(hnepData.spotAttr.RelativeVal.c_str());
  objRule.reId = hnepData.resourceID;
  objRule.ruleId =
      hnepData.deviceID + "-" + hnepData.spotAttr.SignalID + "-" + std::to_string(hnepData.spotAttr.SignalNumber);
  objRule.SPID = hnepData.spotAttr.SignalID;
  objRule.SPName = hnepData.spotAttr.SignalName;
  objRule.SPNum = hnepData.spotAttr.SignalNumber;
  objRule.SPType = std::to_string(int(hnepData.spotAttr.SPType));
  objRule.storageReftime = hnepData.spotAttr.StorageRefTime;
}
}  // namespace xboard
}  // namespace xbrother