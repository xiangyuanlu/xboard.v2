#include "CTCC_rule_dispatch.h"

#include <nlohmann/json.hpp>

#include "CTCC_context.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

bool CTCCSpotData::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>> &nodes) {
  nlohmann::json alarmJs;
  nlohmann::json storageJs;
  int alarmRuleCount = 0;
  int storageRuleCount = 0;
  for (auto &deviceSpotIt : nodes) {
    for (auto &spotIt : deviceSpotIt.second.spotProxys) {
      CTCCResourceData spotData;
      BAlarmRule alarmRule;
      BStorageRule stoargeRule;
      spotData.deviceID = deviceSpotIt.first;
      spotData.deviceName = deviceSpotIt.second.deviceData.DeviceName;
      spotData.resourceID = spotIt.second.resourceID;
      spotData.spotAttr = spotIt.second.spotData.spotMessage;
      spotData.SPID = spotIt.second.spid;
      Info(
          "bnorth:alarm rule spot {}, alarmlevel {}, alarmthreshold {}, "
          "operator {}, start {}, end {}",
          spotData.resourceID, spotData.spotAttr.AlarmLevel,
          spotData.spotAttr.AlarmThreshold, spotData.spotAttr.Operator,
          spotData.spotAttr.StartDelay, spotData.spotAttr.EndDelay);
      if (spotData.spotAttr.AlarmLevel != EnumAlarmLevel::NOALARM && !spotData.spotAttr.AlarmThreshold.empty() &&
          !spotData.spotAttr.Operator.empty() && spotData.spotAttr.StartDelay >= 0 && spotData.spotAttr.EndDelay >= 0) {
        CTCCRuleDispatch::Resource2AlarmRule(spotData, alarmRule);
        AlarmDataConvert::BitchBAlarmRule2Json(alarmRule, alarmJs);
        alarmRuleCount++;
        Info("bnorth:alarm rule spot {}", spotData.resourceID);
      }

      if (!spotData.spotAttr.AbsoluteVal.empty() || !spotData.spotAttr.RelativeVal.empty() ||
          spotData.spotAttr.Period >= 0) {
        CTCCRuleDispatch::Resource2StorageRule(spotData, stoargeRule);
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

int CTCCRuleDispatch::Init(CTCCContext *context) {
  m_context = context;
  m_context->resourceMgr->RegisterParseNotic("ParseRule",
                                             std::bind(&CTCCRuleDispatch::ParseRule, this, std::placeholders::_1));
  m_context->resourceMgr->RegisterClearNotic("ClearRule", std::bind(&CTCCRuleDispatch::ClearRule, this));
  m_context->resourceMgr->RegisterFinishNotice("FinishRule",
                                               std::bind(&CTCCRuleDispatch::FinishParse, this, std::placeholders::_1));
  return 0;
}
int CTCCRuleDispatch::ParseRule(const DeviceProxy<std::vector<std::string>> &deviceSpots) { return 0; }

void CTCCRuleDispatch::ClearRule() {
  m_context->alarmMgr->ResetResource();
  m_context->storageMgr->ResetResource();
  Info("bnorth: clear rule success");
}

void CTCCRuleDispatch::FinishParse(size_t count) {
  CTCCSpotData data;
  m_context->resourceMgr->GetAllResource(data);
  m_context->alarmMgr->BatchAddRule(data.strAlarmRule);
  m_context->storageMgr->BatchAddStorage(data.strStorageRule);
  Info("bnorth: finish parse rule");
}

void CTCCRuleDispatch::Resource2AlarmRule(const CTCCResourceData &cctcData, BAlarmRule &objRule) {
  objRule.reID = cctcData.resourceID;
  objRule.ruleId = cctcData.deviceID + "-" + cctcData.SPID;
  objRule.alarmType = "Threshold";
  objRule.alarmLevel = int(cctcData.spotAttr.AlarmLevel);
  objRule.name = cctcData.spotAttr.SPName;
  objRule.desc = cctcData.spotAttr.SpNiceName;
  objRule.alarmOperator = cctcData.spotAttr.Operator;
  AlarmDataConvert::GetContraryOpString(objRule.alarmOperator, objRule.recoverOperator);

  objRule.option = std::to_string(int(cctcData.spotAttr.OptionID));
  objRule.alarmthreshold = atof(cctcData.spotAttr.AlarmThreshold.c_str());
  objRule.recovethreshold = atof(cctcData.spotAttr.AlarmThreshold.c_str());
  objRule.hysteresis = atof(cctcData.spotAttr.Hysteresis.c_str());
  objRule.startDelay = cctcData.spotAttr.StartDelay;
  objRule.endDelay = cctcData.spotAttr.EndDelay;
  objRule.extends = "";
}

void CTCCRuleDispatch::Resource2StorageRule(const CTCCResourceData &cctcData, BStorageRule &objRule) {
  objRule.reId = cctcData.resourceID;
  objRule.ruleId = cctcData.deviceID + "-" + cctcData.SPID;
  objRule.absoluteVal = atof(cctcData.spotAttr.AbsoluteVal.c_str());
  objRule.intervalVal = cctcData.spotAttr.Period;
  objRule.percentVal = atof(cctcData.spotAttr.RelativeVal.c_str());
  objRule.storageReftime = "";
  objRule.SPID = cctcData.SPID;
  objRule.SPName = cctcData.spotAttr.SPName;
  objRule.SPType = std::to_string(int(cctcData.spotAttr.SPType));
  objRule.deviceId = cctcData.deviceID;
  objRule.deviceName = cctcData.deviceName;
}
}  // namespace xboard
}  // namespace xbrother