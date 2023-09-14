#include "HNEP_rule_dispatch.h"

#include <nlohmann/json.hpp>

#include "HNEP_context.h"
#include "HNEP_util.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

bool HNEPSpotData::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>> &nodes) {
  nlohmann::json alarmJs;
  nlohmann::json storageJs;
  int alarmRuleCount = 0;
  int storageRuleCount = 0;
  for (auto &deviceSpotIt : nodes) {
    for (auto &spotIt : deviceSpotIt.second.spotProxys) {
      HNEPResourceData spotData;
      BAlarmRule alarmRule;
      BStorageRule stoargeRule;
      spotData.deviceID = deviceSpotIt.first;
      spotData.deviceName = deviceSpotIt.second.deviceData.DeviceName;
      spotData.resourceID = spotIt.second.resourceID;
      spotData.spotAttr = spotIt.second.spotData.spotMessage;
      if (!spotData.spotAttr.Operator.empty()) {
        HNEPRuleDispatch::Resource2AlarmRule(spotData, alarmRule);
        AlarmDataConvert::BitchBAlarmRule2Json(alarmRule, alarmJs);
        alarmRuleCount++;
      }
      if (spotData.spotAttr.AbsoluteVal > 0 || spotData.spotAttr.RelativeVal > 0 || spotData.spotAttr.Period > 0) {
        HNEPRuleDispatch::Resource2StorageRule(spotData, stoargeRule);
        StorageDataConvert::BitchBStorage2Json(stoargeRule, storageJs);
        storageRuleCount++;
      }
    }
  }
  strAlarmRule = alarmJs.dump();
  strStorageRule = storageJs.dump();
  Info("bnorth:alarm rule count:{},stoarge rule count:{}", alarmRuleCount, storageRuleCount);
  return true;
}

int HNEPRuleDispatch::Init(HNEPContext *context) {
  m_context = context;
  m_context->resourceMgr->RegisterParseNotic("ParseRule",
                                             std::bind(&HNEPRuleDispatch::ParseRule, this, std::placeholders::_1));
  m_context->resourceMgr->RegisterClearNotic("ClearRule", std::bind(&HNEPRuleDispatch::ClearRule, this));
  m_context->resourceMgr->RegisterFinishNotice("FinishRule",
                                               std::bind(&HNEPRuleDispatch::FinishParse, this, std::placeholders::_1));
  return 0;
}
int HNEPRuleDispatch::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) { return 0; }

void HNEPRuleDispatch::ClearRule() {
  m_context->alarmMgr->ResetResource();
  m_context->storageMgr->ResetResource();
  Info("bnorth: clear rule success");
}

void HNEPRuleDispatch::FinishParse(size_t count) {
  HNEPSpotData data;
  m_context->resourceMgr->GetAllResource(data);
  m_context->alarmMgr->BatchAddRule(data.strAlarmRule);
  m_context->storageMgr->BatchAddStorage(data.strStorageRule);
  Info("bnorth: finish parse rule");
}

void HNEPRuleDispatch::Resource2AlarmRule(const HNEPResourceData &hnepData, BAlarmRule &objRule) {
  objRule.reID = hnepData.resourceID;
  objRule.alarmLevel = int(hnepData.spotAttr.AlarmLevel);
  objRule.alarmOperator = hnepData.spotAttr.Operator;
  objRule.alarmthreshold = hnepData.spotAttr.AlarmThreshold;
  objRule.alarmType = "Threshold";
  objRule.desc = hnepData.spotAttr.SignalName;
  objRule.endDelay = hnepData.spotAttr.EndDelay;
  objRule.name = hnepData.spotAttr.SignalName;
  AlarmDataConvert::GetContraryOpString(objRule.alarmOperator, objRule.recoverOperator);
  objRule.recovethreshold = objRule.alarmthreshold;
  objRule.ruleId = hnepData.deviceID + "-" + hnepData.spotAttr.SignalID + "-" + hnepData.spotAttr.SignalNumber;
  objRule.startDelay = hnepData.spotAttr.StartDelay;
  objRule.extends = hnepData.spotAttr.NMAlarmID;
  objRule.option = "";
}

void HNEPRuleDispatch::Resource2StorageRule(const HNEPResourceData &hnepData, BStorageRule &objRule) {
  objRule.absoluteVal = hnepData.spotAttr.AbsoluteVal;
  objRule.deviceId = hnepData.deviceID;
  objRule.deviceName = hnepData.deviceName;
  objRule.intervalVal = hnepData.spotAttr.Period;
  objRule.percentVal = hnepData.spotAttr.RelativeVal;
  objRule.reId = hnepData.resourceID;
  objRule.ruleId = hnepData.deviceID + "-" + hnepData.spotAttr.SignalID + "-" + hnepData.spotAttr.SignalNumber;
  objRule.SPID = hnepData.spotAttr.SignalID;
  objRule.SPName = hnepData.spotAttr.SignalName;
  objRule.SPNum = hnepData.spotAttr.SignalNumber;
  objRule.SPType = std::to_string(int(hnepData.spotAttr.SPType));
  objRule.storageReftime = hnepData.spotAttr.StorageRefTime;
  objRule.option = "";
  objRule.SUID = "";
}
}  // namespace xboard
}  // namespace xbrother