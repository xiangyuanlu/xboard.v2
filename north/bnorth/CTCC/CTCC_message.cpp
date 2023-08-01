#include "CTCC_message.h"

#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {

//加载单个测点
bool TSemaphore::LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) {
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
  Result = EnumResult::SUCCESS;
  return true;
}

}  // namespace xboard
}  // namespace xbrother