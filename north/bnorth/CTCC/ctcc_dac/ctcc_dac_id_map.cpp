#include "ctcc_dac_id_map.h"

#include "src/common_util.h"

namespace xbrother {
namespace xboard {

bool CTCCDacIDMap::Init(std::set<int>* dacHLTypes) {
  if (!dacHLTypes) return false;
  m_dacHLTypes = dacHLTypes;
  return true;
}

bool CTCCDacIDMap::LoadAll(
    const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) {
  if (!m_dacHLTypes) return false;
  for (const auto& devicePair : nodes) {
    if (m_dacHLTypes->end() != m_dacHLTypes->find(devicePair.second.deviceData.DeviceHLType)) {
      //选择任意一个测点的ResourceID(如0_12_2)，截取前两段得到设备的ResourceID
      if (devicePair.second.spotProxys.empty()) continue;
      auto rid = bnorth_util::GetParentID(devicePair.second.spotProxys.begin()->second.resourceID);
      AddID(devicePair.second.thirdDid, rid);
    }
  }
  return true;
}

void CTCCDacIDMap::AddID(const std::string& deviceID, const std::string& resourceID) {
  std::lock_guard<std::shared_mutex> locker(m_idMtx);
  m_rid2did[resourceID] = deviceID;
  m_did2rid[deviceID] = resourceID;
}

void CTCCDacIDMap::Clear() {
  std::lock_guard<std::shared_mutex> locker(m_idMtx);
  m_rid2did.clear();
  m_did2rid.clear();
}

bool CTCCDacIDMap::Empty() {
  std::shared_lock<std::shared_mutex> locker(m_idMtx);
  return m_rid2did.empty();
}

bool CTCCDacIDMap::Did2Rid(const std::string& did, std::string& rid) {
  auto it = m_did2rid.find(did);
  if (it == m_did2rid.end()) return false;
  rid = it->second;
  return true;
}

bool CTCCDacIDMap::Rid2Did(const std::string& rid, std::string& did) {
  auto it = m_rid2did.find(rid);
  if (it == m_rid2did.end()) return false;
  did = it->second;
  return true;
}

}  // namespace xboard
}  // namespace xbrother