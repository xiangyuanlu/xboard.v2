#include "HNEP_message.h"

#include "HNEP_util.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {

std::vector<std::string> DeviceSignalIDs::GetSPIDS() const {
  std::vector<std::string> result;
  for (auto& tSignalID : TSignalIDs) {
    result.emplace_back(hnep_util::CombineID(tSignalID.ID, tSignalID.SignalNumber));
  }
  return result;
}

//加载单个测点
bool TSemaphore::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  if (!spotNode.spotData.spotValuePtr) return false;
  Type = spotNode.spotData.spotMessage.SPType;
  ID = spotNode.spotData.spotMessage.SignalID;
  SignalNumber = spotNode.spotData.spotMessage.SignalNumber;
  SetupVal = NULL_VALUE;
  if (spotNode.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_INIT ||
      spotNode.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_DELETED) {
    Status = EnumState::INVALID;
    MeasuredVal = NULL_VALUE;
  } else {
    Status = EnumState::NOALARM;
    MeasuredVal = spotNode.spotData.spotValuePtr->spotValue.value;
  }
  Time = util::UnixTime2Str(spotNode.spotData.spotValuePtr->spotValue.timestamp, HNEPDefine::TIME_FORMAT);
  return true;
}

std::string TSemaphore::GetSPID() const { return hnep_util::CombineID(ID, SignalNumber); }

// 加载指定的部分测点时，可能失败，失败时将SPID列入失败列表
bool GetDataAckInfo::LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DeviceTSemaphores deviceTSemaphores;
  bool someFailed = false;
  for (auto& spotIt : spotNodes) {
    TSemaphore tSemaphore;
    if (tSemaphore.LoadSpot(spotIt.second)) {
      deviceTSemaphores.TSemaphores.emplace_back(tSemaphore);
    } else {
      someFailed = true;
      // FailureCause += (spotIt.first + ":" + EnmuFailure::SPID_ERROR + ";");
    }
  }
  Values.devices.emplace_back(deviceTSemaphores);
  //如果没有其他错误，设置成SPID_ERROR
  // if (someFailed && FailureCode.empty()) {
  //   FailureCode = EnmuFailure::SPID_ERROR;
  //   Result = EnumResult::FAILURE;
  // }
  return true;
}

bool GetDataAckInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    DeviceTSemaphores deviceTSemaphores;
    deviceTSemaphores.ID = deviceSpotIt.first;
    for (auto& spotIt : deviceSpotIt.second.spotProxys) {
      TSemaphore tSemaphore;
      tSemaphore.LoadSpot(spotIt.second);
      deviceTSemaphores.TSemaphores.emplace_back(tSemaphore);
    }
    Values.devices.emplace_back(deviceTSemaphores);
  }
  Result = EnumResult::SUCCESS;
  return true;
}

bool GetThresholdAckInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DevicesTThreshold deviceThreshold;
  for (auto& spotIt : spotNodes) {
    TThresholdInfo threshold;
    threshold.AlarmLevel = spotIt.second.spotData.spotMessage.AlarmLevel;
    threshold.ID = spotIt.second.spotData.spotMessage.SignalID;
    threshold.NMAlarmID = spotIt.second.spotData.spotMessage.NMAlarmID;
    threshold.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
    threshold.Threshold = atof(spotIt.second.spotData.spotMessage.AlarmThreshold.c_str());
    threshold.Type = spotIt.second.spotData.spotMessage.SPType;
    deviceThreshold.TThreshold.emplace_back(threshold);
  }
  Values.devices.emplace_back(deviceThreshold);
  return true;
}

bool GetThresholdAckInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    DevicesTThreshold deviceThreshold;
    deviceThreshold.ID = deviceSpotIt.first;
    for (auto& spotIt : deviceSpotIt.second.spotProxys) {
      TThresholdInfo threshold;
      threshold.AlarmLevel = spotIt.second.spotData.spotMessage.AlarmLevel;
      threshold.ID = spotIt.second.spotData.spotMessage.SignalID;
      threshold.NMAlarmID = spotIt.second.spotData.spotMessage.NMAlarmID;
      threshold.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
      threshold.Threshold = atof(spotIt.second.spotData.spotMessage.AlarmThreshold.c_str());
      threshold.Type = spotIt.second.spotData.spotMessage.SPType;
    }
    Values.devices.emplace_back(deviceThreshold);
  }
  Result = EnumResult::SUCCESS;
  return true;
}

bool GetStorageRuleAckInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DevicesTStorage deviceStorage;
  for (auto& spotIt : spotNodes) {
    TStorageRuleInfo storageRule;
    storageRule.AbsoluteVal = atof(spotIt.second.spotData.spotMessage.AbsoluteVal.c_str());
    storageRule.ID = spotIt.second.spotData.spotMessage.SignalID;
    storageRule.RelativeVal = atof(spotIt.second.spotData.spotMessage.RelativeVal.c_str());
    storageRule.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
    storageRule.StorageInterval = spotIt.second.spotData.spotMessage.Period;
    storageRule.StorageRefTime = spotIt.second.spotData.spotMessage.StorageRefTime;
    storageRule.Type = spotIt.second.spotData.spotMessage.SPType;
    deviceStorage.TStorageRule.emplace_back(storageRule);
  }
  Values.devices.emplace_back(deviceStorage);
  return true;
}

bool GetStorageRuleAckInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    DevicesTStorage deviceStorage;
    deviceStorage.ID = deviceSpotIt.first;
    for (auto& spotIt : deviceSpotIt.second.spotProxys) {
      TStorageRuleInfo storageRule;
      storageRule.AbsoluteVal = atof(spotIt.second.spotData.spotMessage.AbsoluteVal.c_str());
      storageRule.ID = spotIt.second.spotData.spotMessage.SignalID;
      storageRule.RelativeVal = atof(spotIt.second.spotData.spotMessage.RelativeVal.c_str());
      storageRule.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
      storageRule.StorageInterval = spotIt.second.spotData.spotMessage.Period;
      storageRule.StorageRefTime = spotIt.second.spotData.spotMessage.StorageRefTime;
      storageRule.Type = spotIt.second.spotData.spotMessage.SPType;
      deviceStorage.TStorageRule.emplace_back(storageRule);
    }
    Values.devices.emplace_back(deviceStorage);
  }
  Result = EnumResult::SUCCESS;
  return true;
}

void TStorageRuleInfo::SetSpot(SpotResource<SpotAttr>& spotResource) {
  spotResource.spotMessage.AbsoluteVal = AbsoluteVal;
  spotResource.spotMessage.RelativeVal = RelativeVal;
  spotResource.spotMessage.Period = StorageInterval;
  spotResource.spotMessage.StorageRefTime = StorageRefTime;
}

void TThresholdInfo::SetSpot(SpotResource<SpotAttr>& spotResource) {
  spotResource.spotMessage.AlarmThreshold = Threshold;
  spotResource.spotMessage.AlarmLevel = AlarmLevel;
  spotResource.spotMessage.NMAlarmID = NMAlarmID;
}

}  // namespace xboard
}  // namespace xbrother