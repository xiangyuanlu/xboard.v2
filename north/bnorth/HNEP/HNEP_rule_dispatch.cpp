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
      HNEPRuleDispatch::HNEPResource2AlarmRule(spotData, alarmRule);
      HNEPRuleDispatch::HNEPResource2StorageRule(spotData, stoargeRule);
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
  objRule.alarmLevel = int(hnepData.AlarmLevel);
  objRule.alarmOperator = hnepData.Operator;
  objRule.alarmthreshold = atof(hnepData.AlarmThreshold.c_str());
  objRule.alarmType = "Threshold";
  objRule.desc = hnepData.SignalName;
  objRule.endDelay = hnepData.EndDelay;
  objRule.hysteresis = atof(hnepData.Hysteresis.c_str());
  objRule.name = hnepData.SignalName;
  objRule.option = hnepData.OptionID;
  AlarmDataConvert::GetContraryOpString(objRule.alarmOperator, objRule.recoverOperator);
  objRule.recovethreshold = objRule.alarmthreshold;
  objRule.ruleId = hnepData.DeviceID + "-" + hnepData.SignalID + "-" + std::to_string(hnepData.SignalNumber);
  objRule.startDelay = hnepData.StartDelay;
}

void HNEPRuleDispatch::Resource2StorageRule(const HNEPResourceData &hnepData, BStorageRule &objRule) {
  objRule.absoluteVal = hnepData.AbsoluteVal;
  objRule.deviceId = hnepData.DeviceID;
  objRule.deviceName = hnepData.DeviceName;
  objRule.intervalVal = hnepData.Period.c_str();
  objRule.option = hnepData.OptionID;
  objRule.percentVal = hnepData.RelativeVal;
  objRule.reId = hnepData.resourceID;
  objRule.ruleId = hnepData.DeviceID + "-" + hnepData.SignalID + "-" + std::to_string(hnepData.SignalNumber);
  objRule.SPID = hnepData.SignalID;
  objRule.SPName = hnepData.SignalName;
  objRule.SPNum = hnepData.SignalNumber;
  objRule.SPType = hnepData.SignalType;
  objRule.storageReftime = hnepData.StorageRefTime;
}
}  // namespace xboard
}  // namespace xbrother