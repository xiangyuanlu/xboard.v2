#include "resource_mgr.h"

#include <unistd.h>

#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
#include "resource_define.h"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_print.hpp"
#include "third_party/xpack-1.0.2/rapidxml/rapidxml_utils.hpp"

namespace xbrother {
namespace xboard {

std::shared_ptr<ResourceMgr> ResourceMgr::m_instance = std::make_shared<ResourceMgr>();

ResourceMgr::ResourceMgr() { m_spotCache = std::make_shared<SpotCache>(); }

ResourceMgr::~ResourceMgr() { resource::SHRCenter::GetInstance().Detach(m_instance); }

std::shared_ptr<ResourceMgr> ResourceMgr::GetInstance() { return m_instance; }

bool ResourceMgr::Init(const std::string& indexFilePath) {
  if (!m_resourceIndex.Load(indexFilePath)) return false;
  resource::SHRCenter::GetInstance().Attach(m_instance);
  InitResourceIndex();
  m_resourceContext.RegisterParseNotic("ResourceMgr",
                                       std::bind(&ResourceMgr::ParseResource, this, std::placeholders::_1));
  m_resourceContext.RegisterClearNotic("ResourceMgr", std::bind(&ResourceMgr::Clear, this));
  return true;
}

void ResourceMgr::Update() {}

void ResourceMgr::Release(const std::string& path) {
  Clear();
  if (access(path.c_str(), F_OK) == F_OK) {
    Info("bnorth: release resource and delete file: {}", path);
    unlink(path.c_str());
  }
}

bool ResourceMgr::LoadCSVResource(const std::string& path) {
  if (access(path.c_str(), F_OK) != F_OK) {
    Error("bnorth: csv resource file {} not found", path);
    return false;
  }
  if (m_resourceContext.LoadFile(path, m_resourceIndex.GetSourceIndexs())) {
    Info("bnorth: file {} applied successfully", path);
    return true;
  }
  if (!m_resourceContext.RecoverFile(path)) {
    Error("bnorth: try to apply the backup file to {} failed", path);
    return false;
  }
  if (m_resourceContext.LoadFile(path, m_resourceIndex.GetSourceIndexs())) {
    Info("bnorth: recover resource successfully");
  } else {
    Info("bnorth: recover resource failed");
  }
  return false;
}

bool ResourceMgr::CheckCSVResource(const std::string& path, std::string& errorMsg) {
  return m_resourceContext.CheckFile(path, m_resourceIndex.GetSourceNames(), errorMsg);
}

//获取单个测点
bool ResourceMgr::GetSpot(const std::string& thirdDid, const std::string& spid, ISpotContainer& spotContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  SpotProxy<SpotResource> targetSpot;
  if (!resource_getter::GetSpot(targetSpot, m_thirdDid2device, thirdDid, spid)) return false;
  return spotContainer.Load(targetSpot);
}

//获取指定单个设备下的所有测点
bool ResourceMgr::GetSpots(const std::string& thirdDid, ISpotsContainer& spotsContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return spotsContainer.Load(deviceIt->second.spotProxys);
}

//获取指定单个设备下指定的部分测点
bool ResourceMgr::GetSpots(const std::string& thirdDid, const std::vector<std::string>& assignSpids,
                           ISpotsContainer& spotsContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  const auto& spots = deviceIt->second.spotProxys;
  std::unordered_map<std::string, SpotProxy<SpotResource>> tempMap;
  for (const auto& spid : assignSpids) {
    auto spotIt = spots.find(spid);
    if (spotIt != spots.end()) {
      tempMap.emplace(spid, spotIt->second);
    } else {
      //不存在的测点,赋空
      tempMap.emplace(spid, SpotProxy<SpotResource>());
    }
  }
  return spotsContainer.Load(tempMap);
}

//获取所有设备或所有测点
bool ResourceMgr::GetAllResource(IAllResourceContainer& allResContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  return allResContainer.Load(m_thirdDid2device);
}

//获取设备信息
bool ResourceMgr::GetDevice(const std::string& thirdDid, IDeviceContainer& deviceContainer) {
  std::shared_lock<std::shared_mutex> locker(m_resMtx);
  auto deviceIt = m_thirdDid2device.find(thirdDid);
  if (deviceIt == m_thirdDid2device.end()) return false;
  return deviceContainer.Load(deviceIt->second.deviceData);
}

void ResourceMgr::Clear() {
  std::lock_guard<std::shared_mutex> locker(m_resMtx);
  m_thirdDid2device.clear();
  m_spotCache->Clear();
  Info("bnorth: clear all resource success");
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

//设备删除时,把相关测点置为删除
void ResourceMgr::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
  for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
    m_spotCache->OnDeviceDeleted(resource_ids->resource_id(i));
  }
}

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
  std::lock_guard<std::shared_mutex> lock(m_resMtx);
  //不能保证同一个设备的测点都归在一组中(取决于点表顺序)
  auto& deviceSpotsResource = m_thirdDid2device[deviceSpots.thirdDid];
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
    // TODO:如果已有该测点且不是相同rid，在m_spotCache中删除该测点以防止泄漏点
    SpotProxy<SpotResource>& spotResource = deviceSpotsResource.spotProxys[rowDataIt->second.spid];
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
  return true;
}

bool ResourceMgr::GetSUConfigInstance(const std::string& filePath, const std::string& GUID) {
  // std::string cfgFilePath = "./SUConfigInstance.xml";
  // if (!xbrother::util::FileExist(filePath)) return false;
  rapidxml::xml_document xmlDoc;
  auto root = xmlDoc.allocate_node(rapidxml::node_pi, xmlDoc.allocate_string("xml version= '1.0' encoding= 'utf-8'"));
  xmlDoc.append_node(root);
  auto supidNode = xmlDoc.allocate_node(rapidxml::node_element, "SU", nullptr);
  supidNode->append_attribute(xmlDoc.allocate_attribute("ID", xmlDoc.allocate_string(GUID.c_str())));
  xmlDoc.append_node(supidNode);

  auto deviceListNode = xmlDoc.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  supidNode->append_node(deviceListNode);
  for (auto& [dekey, devalue] : m_thirdDid2device) {
    auto deviceNode = xmlDoc.allocate_node(rapidxml::node_element, "Device", nullptr);
    auto deviceInfo = devalue.deviceData;
    for (auto& [deAttrName, deAttrIndex] : m_resourceIndex.GetDeviceIndexs()) {
      if (deAttrName == "DeviceType") continue;
      deviceNode->append_attribute(
          xmlDoc.allocate_attribute(deAttrName.c_str(), xmlDoc.allocate_string(deviceInfo[deAttrIndex].c_str())));
    }
    deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceID", xmlDoc.allocate_string(dekey.c_str())));
    deviceNode->append_attribute(xmlDoc.allocate_attribute("Description", nullptr));
    // deviceNode->append_attribute(xmlDoc.allocate_attribute("Description", xmlDoc.allocate_string("aa")));
    // deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceHLType", xmlDoc.allocate_string("bb")));
    // deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceName", xmlDoc.allocate_string("dd")));
    deviceListNode->append_node(deviceNode);
    for (auto& [spkey, spvalue] : devalue.spotProxys) {
      auto spInfo = spvalue.spotData.spotMessage;
      auto spNode = xmlDoc.allocate_node(rapidxml::node_element, "Signal", nullptr);
      for (auto& [spAttrName, spAttrIndex] : m_resourceIndex.GetSpotStoredIndexs()) {
        if (spAttrName == "SignalType" || spAttrName == "AlarmMeaning" || spAttrName == "NormalMeaning" ||
            spAttrName == "MapperValue")
          continue;
        spNode->append_attribute(
            xmlDoc.allocate_attribute(spAttrName.c_str(), xmlDoc.allocate_string(spInfo[spAttrIndex].c_str())));
      }
      spNode->append_attribute(xmlDoc.allocate_attribute("SPID", xmlDoc.allocate_string(spkey.c_str())));
      // spNode->append_attribute(xmlDoc.allocate_attribute("NormalMeaning", xmlDoc.allocate_string("bbb")));
      // spNode->append_attribute(xmlDoc.allocate_attribute("OptionID", xmlDoc.allocate_string("ccc")));
      // spNode->append_attribute(xmlDoc.allocate_attribute("Unit", xmlDoc.allocate_string("ddd")));
      // spNode->append_attribute(xmlDoc.allocate_attribute("SPID", xmlDoc.allocate_string("eee")));
      // spNode->append_attribute(xmlDoc.allocate_attribute("SPName", xmlDoc.allocate_string(spkey.c_str())));
      // spNode->append_attribute(xmlDoc.allocate_attribute("SpNiceName", xmlDoc.allocate_string("hhh")));
      // spNode->append_attribute(xmlDoc.allocate_attribute("SPType", xmlDoc.allocate_string("ggg")));
      deviceNode->append_node(spNode);
    }
  }
  std::ofstream file(filePath);
  file << xmlDoc;
  file.close();
  return true;
}

}  // namespace xboard
}  // namespace xbrother