#include "HNEP_message.h"

namespace xbrother {
namespace xboard {

bool GetThresholdAckInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DevicesTThreshold deviceThreshold;
  bool someFailed = false;
  for (auto& spotIt : spotNodes) {
    TThreshold threshold;
    threshold.AlarmLevel = spotIt.second.spotData.spotMessage.AlarmLevel;
    threshold.ID = spotIt.second.spotData.spotMessage.SignalID;
    threshold.NMAlarmID = spotIt.second.spotData.spotMessage.NMAlarmID;
    threshold.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
    threshold.Threshold = atof(spotIt.second.spotData.spotMessage.AlarmThreshold.c_str());
    threshold.Type = EnumType(atoi(spotIt.second.spotData.spotMessage.SignalType.c_str()));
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
      TThreshold threshold;
      threshold.AlarmLevel = spotIt.second.spotData.spotMessage.AlarmLevel;
      threshold.ID = spotIt.second.spotData.spotMessage.SignalID;
      threshold.NMAlarmID = spotIt.second.spotData.spotMessage.NMAlarmID;
      threshold.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
      threshold.Threshold = atof(spotIt.second.spotData.spotMessage.AlarmThreshold.c_str());
      threshold.Type = EnumType(atoi(spotIt.second.spotData.spotMessage.SignalType.c_str()));
    }
    Values.devices.emplace_back(deviceThreshold);
  }
  Result = EnumResult::SUCCESS;
  return true;
}

bool GetStorageRuleAckInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DevicesTStorage deviceStorage;
  bool someFailed = false;
  for (auto& spotIt : spotNodes) {
    TStorageRule storageRule;
    storageRule.AbsoluteVal = atof(spotIt.second.spotData.spotMessage.AbsoluteVal.c_str());
    storageRule.ID = spotIt.second.spotData.spotMessage.SignalID;
    storageRule.RelativeVal = atof(spotIt.second.spotData.spotMessage.RelativeVal.c_str());
    storageRule.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
    storageRule.StorageInterval = spotIt.second.spotData.spotMessage.Period;
    storageRule.StorageRefTime = spotIt.second.spotData.spotMessage.StorageRefTime;
    storageRule.Type = EnumType(atoi(spotIt.second.spotData.spotMessage.SignalType.c_str()));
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
      TStorageRule storageRule;
      storageRule.AbsoluteVal = atof(spotIt.second.spotData.spotMessage.AbsoluteVal.c_str());
      storageRule.ID = spotIt.second.spotData.spotMessage.SignalID;
      storageRule.RelativeVal = atof(spotIt.second.spotData.spotMessage.RelativeVal.c_str());
      storageRule.SignalNumber = spotIt.second.spotData.spotMessage.SignalNumber;
      storageRule.StorageInterval = spotIt.second.spotData.spotMessage.Period;
      storageRule.StorageRefTime = spotIt.second.spotData.spotMessage.StorageRefTime;
      storageRule.Type = EnumType(atoi(spotIt.second.spotData.spotMessage.SignalType.c_str()));
      deviceStorage.TStorageRule.emplace_back(storageRule);
    }
    Values.devices.emplace_back(deviceStorage);
  }
  Result = EnumResult::SUCCESS;
  return true;
}

}  // namespace xboard
}  // namespace xbrother