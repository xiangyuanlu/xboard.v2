
#pragma once

#include <set>
#include <shared_mutex>

#include "CTCC_define.h"
#include "resource/resource_container.h"

namespace xbrother {
namespace xboard {
class CTCCDacMgr;

//维持门禁控制器DeviceID和ResourceID的映射关系
class CTCCDacIDMap : public IAllResourceContainer<SpotAttr, DeviceAttr> {
 public:
  friend class CTCCDacMgr;

  CTCCDacIDMap() : m_dacTypes(nullptr) {}

  bool Init(std::set<std::string>* dacTypes);

  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;

  void AddID(const std::string& deviceID, const std::string& resourceID);

  void Clear();

  bool Empty();

  bool Did2Rid(const std::string& did, std::string& rid);
  bool Rid2Did(const std::string& rid, std::string& did);

 private:
  std::set<std::string>* m_dacTypes;  //属于门禁控制器的DeviceHLTypes
  std::unordered_map<std::string, std::string> m_did2rid;
  std::unordered_map<std::string, std::string> m_rid2did;
  std::shared_mutex m_idMtx;
};

}  // namespace xboard
}  // namespace xbrother