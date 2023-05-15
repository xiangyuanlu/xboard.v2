#include "resource_mgr.h"

#include "resource_define.h"

namespace xbrother {
namespace xboard {

ResourceMgr::ResourceMgr() { m_spotCache = std::make_shared<SpotCache>(); }

ResourceMgr::~ResourceMgr() {}

bool ResourceMgr::Init(const std::string& indexFilePath) {
  if (!m_resourceIndex.Load(indexFilePath)) return false;
  InitResourceIndex();
  m_resourceContext.RegisterParseNotic("ResourceMgr",
                                       std::bind(&ResourceMgr::ParseResource, this, std::placeholders::_1));
  m_resourceContext.RegisterClearNotic("ResourceMgr", std::bind(&ResourceMgr::Clear, this));
  return true;
}

bool ResourceMgr::InitIndexer(const std::shared_ptr<AbstractIndexer>& indexer) {
  m_indexer = indexer;
  return m_indexer->Load();
}

void ResourceMgr::Update() {}

bool ResourceMgr::LoadCSVResource(const std::string& path) {
  return m_resourceContext.LoadFile(path, m_resourceIndex.GetSourceIndexs());
}

//获取单个测点
bool ResourceMgr::GetSpot(const std::string& thirdDid, const std::string& spid, ISpotContainer& spotContainer) {
  SpotProxy<SpotResource> targetSpot;
  if (!resource_getter::GetSpot(targetSpot, m_thirdDid2device, thirdDid, spid)) return false;
  return spotContainer.Load(targetSpot, m_indexer);
}

//获取指定单个设备下的所有测点
bool ResourceMgr::GetSpots(const std::string& thirdDid, ISpotsContainer& spotsContainer) {
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return spotsContainer.Load(deviceIt->second.spotProxys, m_indexer);
}

//获取指定单个设备下指定的部分测点
bool ResourceMgr::GetSpots(const std::string& thirdDid, const std::vector<std::string>& assignSpids,
                           ISpotsContainer& spotsContainer) {
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  const auto& spots = deviceIt->second.spotProxys;
  std::unordered_map<std::string_view, SpotProxy<SpotResource>> tempMap;
  for (const auto& spid : assignSpids) {
    auto spotIt = spots.find(spid);
    if (spotIt != spots.end()) {
      tempMap.emplace(spotIt->first, spotIt->second);
    }
  }
  return spotsContainer.Load(tempMap, m_indexer);
}

//获取设备信息
bool ResourceMgr::GetDevice(const std::string& thirdDid, IDeviceContainer& deviceContainer) {
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return deviceContainer.Load(deviceIt->second.deviceData, m_indexer);
}

void ResourceMgr::Clear() {
  m_thirdDid2device.clear();
  m_spotCache->Clear();
}

void ResourceMgr::RegisterClearNotic(const std::string& name, ClearCallback callback) {
  return m_resourceContext.RegisterClearNotic(name, callback);
}

void ResourceMgr::RegisterParseNotic(const std::string& name, ParseCallback callback) {
  return m_resourceContext.RegisterParseNotic(name, callback);
}

void ResourceMgr::RegisterFinishNotice(const std::string& name, FinishCallback callback) {
  return m_resourceContext.RegisterFinishNotice(name, callback);
}

void ResourceMgr::Degister(const std::string& name, int unusedType) {
  return m_resourceContext.Degister(name, unusedType);
}

void ResourceMgr::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {}

void ResourceMgr::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {}

void ResourceMgr::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {}

void ResourceMgr::InitResourceIndex() {
  m_device2sourceIndex.clear();
  m_spot2sourceIndex.clear();
  const auto& sourceIndexMap = m_resourceIndex.GetSourceIndexs();
  // deviceSpots中是一个索引，放在deviceSpotsResource中的device和spot中是另一个索引。建立对应关系
  for (const auto& [key, value] : m_resourceIndex.GetDeviceIndexs()) {
    auto indexIt = sourceIndexMap.find(key);
    if (indexIt != sourceIndexMap.end()) m_device2sourceIndex[value] = indexIt->second;
  }
  for (const auto& [key, value] : m_resourceIndex.GetSpotStoredIndexs()) {
    auto indexIt = sourceIndexMap.find(key);
    if (indexIt != sourceIndexMap.end()) m_spot2sourceIndex[value] = indexIt->second;
  }
}

bool ResourceMgr::ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {
  DeviceProxy<SpotResource, DeviceResource> deviceSpotsResource;
  deviceSpotsResource.thirdDid = deviceSpots.thirdDid;

  auto rowDataIt = deviceSpots.spotProxys.begin();
  //任意选取一行，得到设备信息
  const auto& rowData = rowDataIt->second.spotData;
  deviceSpotsResource.deviceData.resize(m_device2sourceIndex.size());
  for (auto& [indexInDevice, indexInSource] : m_device2sourceIndex) {
    deviceSpotsResource.deviceData[indexInDevice] = rowData[indexInSource];
  }
  //加载需要缓存的测点信息
  while (rowDataIt != deviceSpots.spotProxys.end()) {
    SpotProxy<SpotResource> spotResource;
    spotResource.spotData.spotMessage.resize(m_spot2sourceIndex.size());
    for (auto& [indexInSpot, indexInSource] : m_spot2sourceIndex) {
      spotResource.spotData.spotMessage[indexInSpot] = rowDataIt->second.spotData[indexInSource];
    }
    spotResource.spid = rowDataIt->second.spid;
    spotResource.resourceID = rowDataIt->second.resourceID;
    //关联测点值
    spotResource.spotData.spotValuePtr = m_spotCache->SetSpot(spotResource.resourceID);

    rowDataIt++;
  }
}

}  // namespace xboard
}  // namespace xbrother