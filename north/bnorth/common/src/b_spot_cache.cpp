#include "b_spot_cache.h"

#include "common_util.h"

namespace xbrother {
namespace xboard {
BSpotCache::BSpotCache() {}

void BSpotCache::LoadRow(const std::string& thirdDid, const std::string& spid, const std::string& rid,
                         const std::vector<std::string>& dataRow) {
  std::lock_guard<std::shared_mutex> lock(m_mtx);
  //第三方测点map总是大于本地map，先添加本地测点值
  std::shared_ptr<SpotData> valuePtr;
  //添加到本地ID编码
  auto deviceRid = string_util::GetParentID(rid);
  auto localSpotsIt = m_localDeviceSpots.find(deviceRid);
  if (localSpotsIt == m_localDeviceSpots.end()) {
    localSpotsIt = m_localDeviceSpots.emplace(deviceRid, Rid2SpotData()).first;
  }
  auto& rid2SpotData = localSpotsIt->second;
  auto spotIt = rid2SpotData.find(rid);
  if (spotIt == rid2SpotData.end()) {
    valuePtr = std::make_shared<SpotData>();
    rid2SpotData[rid] = valuePtr;
  } else {
    valuePtr = spotIt->second;
  }
  //添加第三方ID编码
  resource_setter::SetSpot(m_thirdDeviceSpots, thirdDid, spid, rid, valuePtr);
}

//更新测点值，按设备更新，只更新已添加的测点
void BSpotCache::UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                             const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  auto device2postsIt = m_localDeviceSpots.find(boardInfo->resource_id);
  if (device2postsIt != m_localDeviceSpots.end()) {
    for (auto spotValue : *spotValues) {
      auto spotIt = device2postsIt->second.find(spotValue.resource_id);
      if (spotIt != device2postsIt->second.end()) {
        //值队列推送的是数组指针，不去猜测实现方式，直接复制一份测点值SpotValue
        spotIt->second->spotValue = spotValue;
      }
    }
  }
}

}  // namespace xboard
}  // namespace xbrother