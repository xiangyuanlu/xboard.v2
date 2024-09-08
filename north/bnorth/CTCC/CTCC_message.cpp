#include "CTCC_message.h"

#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {

//加载单个测点
bool TSemaphore::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  //值指针为空时标识测点不存在
  if (!spotNode.spotData.spotValuePtr) return false;
  Type = spotNode.spotData.spotMessage.SPType;
  SPID = spotNode.spid;
  ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->spotValue.timestamp, CTCCDefine::TIME_FORMAT);
  if (Type < EnumType::TI) {
    //下越界type,设置为INVALID
    Status = EnumState::INVALID;
  } else if (Type < EnumType::DO) {
    if (Type == EnumType::DI) {
      //遥信,上报**含义
      Meanings = spotNode.spotData.spotValuePtr->alarmLevel == BNORTH_SPOTALARM_INIT ? EnumDeviceMeanings::Normal
                                                                                     : EnumDeviceMeanings::Alarm;
    }
    //阈值,遥信,遥测上报数据
    if (spotNode.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_INIT ||
        spotNode.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_DELETED) {
      Status = EnumState::INVALID;
    } else {
      Status = EnumState(spotNode.spotData.spotValuePtr->alarmLevel);
      MeasuredVal = spotNode.spotData.spotValuePtr->spotValue.value;
    }
  } else {
    //遥控遥调,只上报测点;上越界type,同样设置为INVALID
    Status = EnumState::INVALID;
  }
  return true;
}

bool DeviceTSemaphores::LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  for (auto& spotIt : spotNodes) {
    TSemaphore tSemaphore;
    if (tSemaphore.LoadSpot(spotIt.second)) TSemaphores.emplace_back(tSemaphore);
  }
  return true;
}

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
      FailureCause += (spotIt.first + ":" + EnmuFailure::SPID_ERROR + ";");
    }
  }
  Values.devices.emplace_back(deviceTSemaphores);
  //如果没有其他错误，设置成SPID_ERROR
  if (someFailed && FailureCode.empty()) {
    FailureCode = EnmuFailure::SPID_ERROR;
    Result = EnumResult::FAILURE;
  }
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
  return true;
}

bool SPConfigOptionInfo::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
  //值指针为空时标识测点不存在
  if (!spotNode.spotData.spotValuePtr) return false;
  Type = spotNode.spotData.spotMessage.SPType;
  SPID = spotNode.spid;
  OptionID = spotNode.spotData.spotMessage.OptionID;
  return true;
}

bool GetConfigOptionACKInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  DeviceConfigOptionInfo deviceConfigOptionInfo;
  bool someFailed = false;
  for (auto& spotIt : spotNodes) {
    SPConfigOptionInfo sPConfigOptionInfo;
    if (sPConfigOptionInfo.LoadSpot(spotIt.second)) {
      deviceConfigOptionInfo.TConfigOption.emplace_back(sPConfigOptionInfo);
    } else {
      someFailed = true;
      FailureCause += (spotIt.first + ":" + EnmuFailure::SPID_ERROR + ";");
    }
  }
  Values.devices.emplace_back(deviceConfigOptionInfo);
  //如果没有其他错误，设置成SPID_ERROR
  if (someFailed && FailureCode.empty()) {
    FailureCode = EnmuFailure::SPID_ERROR;
    Result = EnumResult::FAILURE;
  }
  return true;
}

bool GetConfigOptionACKInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    DeviceConfigOptionInfo deviceConfigOptionInfo;
    deviceConfigOptionInfo.ID = deviceSpotIt.first;
    for (auto& spotIt : deviceSpotIt.second.spotProxys) {
      SPConfigOptionInfo sPConfigOptionInfo;
      sPConfigOptionInfo.LoadSpot(spotIt.second);
      deviceConfigOptionInfo.TConfigOption.emplace_back(sPConfigOptionInfo);
    }
    Values.devices.emplace_back(deviceConfigOptionInfo);
  }
  return true;
}

bool GetSORecouceInfo::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    SODeviceID device;
    device.DeviceID = deviceSpotIt.first;
    DeviceList.emplace_back(device);
  }
  return true;
}

bool SODeviceResourceInfo::LoadSpots(
    const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) {
  for (auto& spotIt : spotNodes) {
    SOResource.SOName = spotIt.second.spotData.spotMessage.SOName;
    SOResource.SO_Manufac = spotIt.second.spotData.spotMessage.SO_Manufac;
    SOResource.SO_Model = spotIt.second.spotData.spotMessage.SO_Model;
    SOResource.SO_OutputCapacity = spotIt.second.spotData.spotMessage.SO_OutputCapacity;
    SOResource.SO_OutputUnit = spotIt.second.spotData.spotMessage.SO_OutputUnit;
    SOResource.SO_StartTime = spotIt.second.spotData.spotMessage.SO_StartTime;
    break;
  }
  return true;
}

bool SODeviceResourceList::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  for (auto& deviceSpotIt : nodes) {
    SODeviceResourceInfo deviceInfo;
    deviceInfo.ID = deviceSpotIt.first;
    SOResourceInfo info;
    for (auto& spotIt : deviceSpotIt.second.spotProxys) {
      info.SOName = spotIt.second.spotData.spotMessage.SOName;
      info.SO_Manufac = spotIt.second.spotData.spotMessage.SO_Manufac;
      info.SO_Model = spotIt.second.spotData.spotMessage.SO_Model;
      info.SO_OutputCapacity = spotIt.second.spotData.spotMessage.SO_OutputCapacity;
      info.SO_OutputUnit = spotIt.second.spotData.spotMessage.SO_OutputUnit;
      info.SO_StartTime = spotIt.second.spotData.spotMessage.SO_StartTime;
      break;
    }
    Device.push_back(deviceInfo);
  }
  return true;
}

}  // namespace xboard
}  // namespace xbrother