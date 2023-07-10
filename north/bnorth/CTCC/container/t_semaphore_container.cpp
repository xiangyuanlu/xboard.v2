
#include "t_semaphore_container.h"

#include "CTCC_center.h"
#include "CTCC_define.h"
#include "pkg/util/time/x_format.h"

namespace xbrother {
namespace xboard {
using namespace ctcc;

namespace TSemaphoreAdapter {

// 本地Spot转成TSemaphore,用于获取值
ConvertResult Spot2TSemaphore(const SpotProxy<SpotResource>& spotSource, const CTCCSpotIndexer& indexer,
                              TSemaphore& result) {
  result.SPID = spotSource.spid;
  int msgSize = spotSource.spotData.spotMessage.size();
  if (msgSize == 0) return ConvertResult::Not_Found;
  auto index = indexer.SPType();
  if (msgSize <= index) return ConvertResult::Config_Error;
  result.Type = EnumType(atoi(spotSource.spotData.spotMessage[index].c_str()));
  result.ReportTime =
      util::UnixTime2Str(spotSource.spotData.spotValuePtr->spotValue.timestamp, CTCCDefine::TIME_FORMAT);
  if (result.Type < EnumType::TI) {
    //下越界type,设置为INVALID
    result.Status = EnumState::INVALID;
  } else if (result.Type < EnumType::DO) {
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
    //遥控遥调,只上报测点;上越界type,同样设置为INVALID
    result.Status = EnumState::INVALID;
  }
  return ConvertResult::Success;
}

}  // namespace TSemaphoreAdapter

bool TSemaphoreContainer::Load(const SpotProxy<SpotResource>& spotNode) {
  return TSemaphoreAdapter::ConvertResult::Success ==
         TSemaphoreAdapter::Spot2TSemaphore(spotNode, CTCCCenter::GetInstance().GetIndexer().GetSpotIndexer(),
                                            m_buffer);
}

void TSemaphoreContainer::GetTSemaphore(TSemaphore& result) { result = std::move(m_buffer); }

bool TSemaphoresContainer::Load(const std::unordered_map<std::string, SpotProxy<SpotResource>>& spotNodes) {
  const auto& spotIndexer = CTCCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  for (const auto& [key, spotNode] : spotNodes) {
    TSemaphore spot;
    auto convertRes = TSemaphoreAdapter::Spot2TSemaphore(spotNode, spotIndexer, spot);
    switch (convertRes) {
      case TSemaphoreAdapter::ConvertResult::Success:
        m_successSpots.emplace_back(spot);
        break;
      case TSemaphoreAdapter::ConvertResult::Not_Found:
        m_notFoundSpids.emplace_back(key);
        break;
      default:
        return false;
    }
  }
  return true;
}

void TSemaphoresContainer::GetTSemaphores(std::vector<TSemaphore>& result) { result = std::move(m_successSpots); }

const std::vector<std::string>& TSemaphoresContainer::GetNotFoundSpids() { return m_notFoundSpids; }

bool AllTSemaphoreContainer::Load(
    const std::unordered_map<std::string, DeviceProxy<SpotResource, DeviceResource>>& nodes) {
  const auto& spotIndexer = CTCCCenter::GetInstance().GetIndexer().GetSpotIndexer();
  for (const auto& [thirdDid, deviceSpots] : nodes) {
    DeviceTSemaphores deviceTSemaphores;
    deviceTSemaphores.ID = thirdDid;
    for (auto& spotPair : deviceSpots.spotProxys) {
      TSemaphore spot;
      if (TSemaphoreAdapter::ConvertResult::Success !=
          TSemaphoreAdapter::Spot2TSemaphore(spotPair.second, spotIndexer, spot))
        return false;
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
