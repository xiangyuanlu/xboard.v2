#include "spot_cache.h"

#include "src/common_util.h"

namespace xbrother {
namespace xboard {

//添加测点，返回这个测点的指针(只在尚未创建时创建对象)
std::shared_ptr<BSpotValue> SpotCache::SetSpot(const std::string& resourceID) {
  std::shared_ptr<BSpotValue> valuePtr;
  auto deviceRid = bnorth_util::GetParentID(resourceID);
  std::lock_guard<std::shared_mutex> locker(m_mtx);
  auto localSpotsIt = m_localDeviceSpots.find(deviceRid);
  //没有设备就创建
  if (localSpotsIt == m_localDeviceSpots.end()) {
    localSpotsIt = m_localDeviceSpots.emplace(deviceRid, Rid2SpotData()).first;
  }
  auto& rid2SpotData = localSpotsIt->second;
  auto spotIt = rid2SpotData.find(resourceID);
  //没有测点就创建
  if (spotIt == rid2SpotData.end()) {
    valuePtr = std::make_shared<BSpotValue>();
    valuePtr->spotValue.value = BNORTH_SPOTVALUE_INIT;
    valuePtr->alarmLevel = BNORTH_SPOTALARM_INIT;
    rid2SpotData[resourceID] = valuePtr;
  } else {
    valuePtr = spotIt->second;
  }
  return valuePtr;
}

//把相关测点置为删除
bool SpotCache::OnDeviceDeleted(const std::string& resourceID) {
  std::lock_guard<std::shared_mutex> locker(m_mtx);
  auto deviceIt = m_localDeviceSpots.find(resourceID);
  if (deviceIt == m_localDeviceSpots.end()) return false;
  for (const auto& spotIt : deviceIt->second) {
    spotIt.second->spotValue.value = BNORTH_SPOTVALUE_DELETED;
  }
}

//更新测点值，按设备更新，只更新已添加的测点
void SpotCache::UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                            const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  std::lock_guard<std::shared_mutex> locker(m_mtx);
  auto device2postsIt = m_localDeviceSpots.find(boardInfo->resource_id);
  if (device2postsIt != m_localDeviceSpots.end()) {
    for (const auto& spotValue : *spotValues) {
      auto spotIt = device2postsIt->second.find(spotValue.resource_id);
      if (spotIt != device2postsIt->second.end()) {
        //值队列推送的是数组指针，不去猜测实现方式，直接复制一份测点值SpotValue
        if (spotIt->second->spotValue.timestamp < spotValue.timestamp) {
          spotIt->second->spotValue = spotValue;
        }
      }
    }
  }
}

bool SpotCache::SetSpotAlarm(const std::string& resourceID, int alarmLevel) {
  auto deviceRid = bnorth_util::GetParentID(resourceID);
  std::lock_guard<std::shared_mutex> locker(m_mtx);
  auto localSpotsIt = m_localDeviceSpots.find(deviceRid);
  if (localSpotsIt == m_localDeviceSpots.end()) return false;
  auto& rid2SpotData = localSpotsIt->second;
  auto spotIt = rid2SpotData.find(resourceID);
  if (spotIt == rid2SpotData.end()) return false;
  spotIt->second->alarmLevel = alarmLevel;
  return true;
}

void SpotCache::Clear() {
  std::lock_guard<std::shared_mutex> locker(m_mtx);
  m_localDeviceSpots.clear();
}

}  // namespace xboard
}  // namespace xbrother