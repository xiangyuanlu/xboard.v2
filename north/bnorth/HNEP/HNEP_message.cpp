#include "HNEP_message.h"

#include "HNEP_center.h"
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
    Status = EnumState::NORMAL;
    MeasuredVal = spotNode.spotData.spotValuePtr->spotValue.value;
  }
  Time = util::UnixTime2Str(spotNode.spotData.spotValuePtr->spotValue.timestamp, HNEPDefine::TIME_FORMAT);
  return true;
}

std::string TSemaphore::GetSPID() const { return hnep_util::CombineID(ID, SignalNumber); }

bool TThresholdInfo::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  if (!spotNode.spotData.spotValuePtr) return false;
  AlarmLevel = spotNode.spotData.spotMessage.AlarmLevel;
  ID = spotNode.spotData.spotMessage.SignalID;
  NMAlarmID = spotNode.spotData.spotMessage.NMAlarmID;
  SignalNumber = spotNode.spotData.spotMessage.SignalNumber;
  Threshold = spotNode.spotData.spotMessage.AlarmThreshold;
  Type = spotNode.spotData.spotMessage.SPType;
  return true;
}

std::string TThresholdInfo::GetSPID() const { return hnep_util::CombineID(ID, SignalNumber); }

bool TStorageRuleInfo::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  if (!spotNode.spotData.spotValuePtr) return false;
  AbsoluteVal = spotNode.spotData.spotMessage.AbsoluteVal;
  ID = spotNode.spotData.spotMessage.SignalID;
  RelativeVal = spotNode.spotData.spotMessage.RelativeVal;
  SignalNumber = spotNode.spotData.spotMessage.SignalNumber;
  StorageInterval = spotNode.spotData.spotMessage.Period;
  StorageRefTime = spotNode.spotData.spotMessage.StorageRefTime;
  Type = spotNode.spotData.spotMessage.SPType;
  return true;
}

std::string TStorageRuleInfo::GetSPID() const { return hnep_util::CombineID(ID, SignalNumber); }

bool TSignal::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  if (!spotNode.spotData.spotValuePtr) return false;
  SignalName = spotNode.spotData.spotMessage.SignalName;
  Type = spotNode.spotData.spotMessage.SPType;
  ID = spotNode.spotData.spotMessage.SignalID;
  SignalNumber = spotNode.spotData.spotMessage.SignalNumber;
  Threshold = spotNode.spotData.spotMessage.AlarmThreshold;
  AlarmLevel = spotNode.spotData.spotMessage.AlarmLevel;
  NMAlarmID = spotNode.spotData.spotMessage.NMAlarmID;
  return true;
}

std::string TSignal::GetSPID() const { return hnep_util::CombineID(ID, SignalNumber); }

void TSignal::SetSpot(SpotResource<SpotAttr>& spotResource) {
  spotResource.spotMessage.SignalName = SignalName;
  spotResource.spotMessage.AlarmThreshold = Threshold;
  spotResource.spotMessage.SPType = Type;
  spotResource.spotMessage.AlarmLevel = AlarmLevel;
  spotResource.spotMessage.NMAlarmID = NMAlarmID;
}

bool TDevConf::LoadDeviceSpots(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& node) {
  auto& localInfo = HNEPCenter::GetInstance().Context()->cfg->localInfoConf;
  SiteID = localInfo.SiteID;
  SiteName = localInfo.SiteName;
  RoomID = localInfo.RoomID;
  RoomName = localInfo.RoomName;
  DeviceID = node.thirdDid;
  DeviceName = node.deviceData.DeviceName;
  DeviceType = node.deviceData.DeviceType;
  DeviceSubType = node.deviceData.DeviceSubType;
  Model = node.deviceData.Model;
  Brand = node.deviceData.Brand;
  RatedCapacity = node.deviceData.RatedCapacity;
  Version = node.deviceData.Version;
  BeginRunTime = node.deviceData.BeginRunTime;
  DevDescribe = node.deviceData.DevDescribe;
  ConfRemark = node.deviceData.ConfRemark;

  Signals.Count = node.spotProxys.size();
  for (auto& spotIt : node.spotProxys) {
    TSignal tSignal;
    tSignal.LoadSpot(spotIt.second);
    Signals.Signals.emplace_back(tSignal);
  }
  return true;
}

void TDevConf::SetDevice(DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& node) {
  node.deviceData.DeviceName = DeviceName;
  node.deviceData.DeviceType = DeviceType;
  node.deviceData.DeviceSubType = DeviceSubType;
  node.deviceData.Model = Model;
  node.deviceData.Brand = Brand;
  node.deviceData.RatedCapacity = RatedCapacity;
  node.deviceData.Version = Version;
  node.deviceData.BeginRunTime = BeginRunTime;
  node.deviceData.DevDescribe = DevDescribe;
  node.deviceData.ConfRemark = ConfRemark;
  for (auto& signal : Signals.Signals) {
    auto spotIt = node.spotProxys.find(hnep_util::CombineID(signal.ID, signal.SignalNumber));
    if (spotIt != node.spotProxys.end()) signal.SetSpot(spotIt->second.spotData);
  }
}

// 加载指定的部分测点时，可能失败(实际上不存在这种使用场景)
bool GetDataAckInfo::LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DeviceTSemaphores deviceTSemaphores;
  for (auto& spotIt : spotNodes) {
    TSemaphore tSemaphore;
    if (tSemaphore.LoadSpot(spotIt.second)) deviceTSemaphores.TSemaphores.emplace_back(tSemaphore);
  }
  Values.devices.emplace_back(deviceTSemaphores);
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
    if (threshold.LoadSpot(spotIt.second)) deviceThreshold.TThreshold.emplace_back(threshold);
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
      threshold.LoadSpot(spotIt.second);
      deviceThreshold.TThreshold.emplace_back(threshold);
    }
    Values.devices.emplace_back(deviceThreshold);
  }
  Result = EnumResult::SUCCESS;
  return true;
}

bool SendDevConfDataInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    TDevConf tDevConf;
    tDevConf.LoadDeviceSpots(deviceSpotIt.second);
    Values.devices.emplace_back(tDevConf);
  }
  return true;
}

bool GetStorageRuleAckInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DevicesTStorage deviceStorage;
  for (auto& spotIt : spotNodes) {
    TStorageRuleInfo storageRule;
    if (storageRule.LoadSpot(spotIt.second)) deviceStorage.TStorageRule.emplace_back(storageRule);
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
      storageRule.LoadSpot(spotIt.second);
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