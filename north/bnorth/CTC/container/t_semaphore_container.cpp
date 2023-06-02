
#include "t_semaphore_container.h"

#include "CTC_center.h"
#include "CTC_define.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {
using namespace ctc;

namespace TSemaphoreAdapter {
bool Spot2TSemaphore(const SpotProxy<SpotResource>& spotSource, const CTCSpotIndexer& indexer, TSemaphore& result) {
  //遥控遥调,status为6(无效),其余为空
  //其余点是原始数据
  spotSource.spotData.spotMessage[indexer.SignalType()];
  if (spotSource.spotData.spotValuePtr->spotValue.value == BNORTH_SPOTVALUE_INIT) {
  }
  result.MeasuredVal = spotSource.spotData.spotValuePtr->spotValue.value;
  return true;
}

}  // namespace TSemaphoreAdapter

bool TSemaphoreContainer::Load(const SpotProxy<SpotResource>& spotNode) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  // TODO：设置meaning、status，转化Type
  m_buffer.SPID = spotNode.spid;
  m_buffer.MeasuredVal = spotNode.spotData.spotValuePtr->spotValue.value;
  m_buffer.ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->spotValue.timestamp, CTCDefine::TIME_FORMAT);

  // m_buffer.Type = spotNode.spotData.spotMessage[spotIndexer.SignalType()];
  return true;
}

void TSemaphoreContainer::GetTSemaphore(TSemaphore& result) { result = std::move(m_buffer); }

bool TSemaphoresContainer::Load(const std::unordered_map<std::string, SpotProxy<SpotResource>>& spotNodes) {
  const auto& spotIndexer = CTCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  for (const auto& [key, spotNode] : spotNodes) {
    TSemaphore spot;
    spot.SPID = key;
    spot.MeasuredVal = spotNode.spotData.spotValuePtr->spotValue.value;
    spot.ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->spotValue.timestamp, CTCDefine::TIME_FORMAT);
    // spot.Type = spotNode.spotData.spotMessage[spotIndexer.SignalType()];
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
      spot.SPID = spid;
      spot.MeasuredVal = spotNode.spotData.spotValuePtr->spotValue.value;
      spot.ReportTime = util::UnixTime2Str(spotNode.spotData.spotValuePtr->spotValue.timestamp, CTCDefine::TIME_FORMAT);
      // spot.Type = spotNode.spotData.spotMessage[spotIndexer.SignalType()];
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
