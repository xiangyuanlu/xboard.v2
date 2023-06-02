
#include "t_semaphore_container.h"

#include "CTC_center.h"
#include "CTC_define.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {
using namespace ctc;

namespace TSemaphoreAdapter {

// 本地Spot转成TSemaphore,用于获取值
bool Spot2TSemaphore(const SpotProxy<SpotResource>& spotSource, const CTCSpotIndexer& indexer, TSemaphore& result) {
  result.SPID = spotSource.spid;
  auto typeIt = strType2EnumType.find(spotSource.spotData.spotMessage[indexer.SignalType()]);
  if (typeIt == strType2EnumType.end()) return false;
  result.Type = typeIt->second;
  result.ReportTime = util::UnixTime2Str(spotSource.spotData.spotValuePtr->spotValue.timestamp, CTCDefine::TIME_FORMAT);

  if (result.Type < EnumType::DO) {
    if (result.Type == EnumType::DI) {
      //遥信,上报**含义
      result.Meanings = spotSource.spotData.spotValuePtr->alarmLevel == BNORTH_SPOTALARM_INIT
                            ? EnumDeviceMeanings::Normal
                            : EnumDeviceMeanings::Alarm;
    }
    //阈值,遥信,遥测上报数据
    if (spotSource.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_INIT ||
        spotSource.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_DELETED) {
      result.Status = EnumState::INVALID;
    } else {
      result.Status = EnumState(spotSource.spotData.spotValuePtr->alarmLevel);
      result.MeasuredVal = spotSource.spotData.spotValuePtr->spotValue.value;
    }
  } else {
    //遥控遥调,只上报测点
    result.Status = EnumState::INVALID;
  }
  return true;
}

}  // namespace TSemaphoreAdapter

bool TSemaphoreContainer::Load(const SpotProxy<SpotResource>& spotNode) {
  return TSemaphoreAdapter::Spot2TSemaphore(spotNode, CTCCenter::GetInstance().GetIndexer().GetSpotIndexer(), m_buffer);
}

void TSemaphoreContainer::GetTSemaphore(TSemaphore& result) { result = std::move(m_buffer); }

bool TSemaphoresContainer::Load(const std::unordered_map<std::string, SpotProxy<SpotResource>>& spotNodes) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  for (const auto& [key, spotNode] : spotNodes) {
    TSemaphore spot;
    if (!TSemaphoreAdapter::Spot2TSemaphore(spotNode, spotIndexer, spot)) return false;
    m_buffer.emplace_back(spot);
  }
  return true;
}

void TSemaphoresContainer::GetTSemaphores(std::vector<TSemaphore>& result) { result = std::move(m_buffer); }

bool AllTSemaphoreContainer::Load(
    const std::unordered_map<std::string, DeviceProxy<SpotResource, DeviceResource>>& nodes) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  for (const auto& [thirdDid, deviceSpots] : nodes) {
    DeviceTSemaphores deviceTSemaphores;
    deviceTSemaphores.ID = thirdDid;
    for (const auto& [spid, spotNode] : deviceSpots.spotProxys) {
      TSemaphore spot;
      if (!TSemaphoreAdapter::Spot2TSemaphore(spotNode, spotIndexer, spot)) return false;
      deviceTSemaphores.TSemaphores.emplace_back(spot);
    }
    m_buffer.devices.emplace_back(deviceTSemaphores);
  }
  return true;
}

void AllTSemaphoreContainer::GetAllDeviceTSemaphores(DeviceList<DeviceTSemaphores>& result) {
  result = std::move(m_buffer);
}

}  // namespace xboard
}  // namespace xbrother
