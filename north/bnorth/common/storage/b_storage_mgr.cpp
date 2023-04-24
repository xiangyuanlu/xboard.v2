#include "b_storage_mgr.h"

#include "pkg/error/error_code.h"
namespace xbrother {
namespace xboard {
StorageMgr::StorageMgr() {}
StorageMgr::~StorageMgr() {}

int StorageMgr::SetStorageRule(const TStorageMap &storageMap) {
  m_storageRule = storageMap;
  for (auto &storage : storageMap) {
    std::string strDeviceID = storage.first;
    auto spIds = storage.second;
    for (auto &spid : spIds) {
      std::string ownReid = B2Own(storage.first);
      IBStorage *stoageHandle{nullptr};
      if (spid.absoluteVal > 0.f) {
        stoageHandle = BStorageFactory::CreateStorage(BStorageType::ABSOLUTE);
        stoageHandle->Unmarshal(std::to_string(spid.absoluteVal));
      } else if (spid.relatuveVal > 0.f) {
        stoageHandle = BStorageFactory::CreateStorage(BStorageType::RELATUVE);
        stoageHandle->Unmarshal(std::to_string(spid.relatuveVal));
      } else if (spid.storageInterval > 0.f) {
        stoageHandle = BStorageFactory::CreateStorage(BStorageType::INTERVEL);
        stoageHandle->Unmarshal(std::to_string(spid.storageInterval));
      }
      if (stoageHandle)
        m_reid2Storage[ownReid] = stoageHandle;
    }
  }

  return SUCCESS_X;
}

int StorageMgr::GetStorageRule(const DeviceList &devices, TStorageMap &successStorage, TStorageMap &failStorage) {
  if (devices.empty()) {
    successStorage = m_storageRule;
    failStorage.clear();
  }
  for (auto &d : devices) {
    auto it = m_storageRule.find(d);
    if (it != m_storageRule.end()) {
      successStorage[d] = it->second;
    } else {
      failStorage[d] = {};
    }
  }
  return SUCCESS_X;
}

IBStorage *StorageMgr::GetStorageHandle(const std::string &strReid) {
  auto it = m_reid2Storage.find(strReid);
  return it != m_reid2Storage.end() ? it->second : nullptr;
}

std::string StorageMgr::Own2B(const std::string &ownID) {
  return "001";
}
std::string StorageMgr::B2Own(const std::string &bID) {
  return "001";
}

}  // namespace xboard
}  // namespace xbrother