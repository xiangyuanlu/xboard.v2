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

ResourceMgr::~ResourceMgr() {
  //不取消注册也没事，资源中心自动销毁空的订阅者
  // TODO：主动取消注册(下面这种方法会崩溃，因为析构时shared_from_this不可用)
  // resource::SHRCenter::GetInstance().Detach(shared_from_this());
}

bool ResourceMgr::Init(const std::string& indexFilePath, SpotCache* spotCache) {
  m_spotCache = spotCache;
  resource::SHRCenter::GetInstance().Attach(shared_from_this());
  return m_sourceIndex.Load(indexFilePath) && m_IDAccessor->LoadIndex(m_sourceIndex.indexs);
}

void ResourceMgr::Release(const std::string& path) {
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
  if (m_resourceContext.LoadFile(path, m_IDAccessor)) {
    Info("bnorth: file {} applied successfully", path);
    return true;
  }
  if (!m_resourceContext.RecoverFile(path)) {
    Error("bnorth: try to apply the backup file to {} failed", path);
    return false;
  }
  if (m_resourceContext.LoadFile(path, m_IDAccessor)) {
    Info("bnorth: recover resource successfully");
  } else {
    Info("bnorth: recover resource failed");
  }
  return false;
}

bool ResourceMgr::CheckCSVResource(const std::string& path, std::string& errorMsg) {
  return m_resourceContext.CheckFile(path, m_sourceIndex.names, errorMsg);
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

bool ResourceMgr::GetSUConfigInstance(const std::string& filePath, const std::string& GUID) {
  // rapidxml::xml_document xmlDoc;
  // auto root = xmlDoc.allocate_node(rapidxml::node_pi, xmlDoc.allocate_string("xml version= '1.0' encoding=
  // 'utf-8'")); xmlDoc.append_node(root); auto supidNode = xmlDoc.allocate_node(rapidxml::node_element, "SU", nullptr);
  // supidNode->append_attribute(xmlDoc.allocate_attribute("ID", xmlDoc.allocate_string(GUID.c_str())));
  // xmlDoc.append_node(supidNode);

  // auto deviceListNode = xmlDoc.allocate_node(rapidxml::node_element, "DeviceList", nullptr);
  // supidNode->append_node(deviceListNode);
  // for (auto& [dekey, devalue] : m_thirdDid2device) {
  //   auto deviceNode = xmlDoc.allocate_node(rapidxml::node_element, "Device", nullptr);
  //   auto deviceInfo = devalue.deviceData;
  //   for (auto& [deAttrName, deAttrIndex] : m_resourceIndex.GetDeviceIndexs()) {
  //     if (deAttrName == "DeviceType") continue;
  //     deviceNode->append_attribute(
  //         xmlDoc.allocate_attribute(deAttrName.c_str(), xmlDoc.allocate_string(deviceInfo[deAttrIndex].c_str())));
  //   }
  //   deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceID", xmlDoc.allocate_string(dekey.c_str())));
  //   deviceNode->append_attribute(xmlDoc.allocate_attribute("Description", nullptr));
  //   // deviceNode->append_attribute(xmlDoc.allocate_attribute("Description", xmlDoc.allocate_string("aa")));
  //   // deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceHLType", xmlDoc.allocate_string("bb")));
  //   // deviceNode->append_attribute(xmlDoc.allocate_attribute("DeviceName", xmlDoc.allocate_string("dd")));
  //   deviceListNode->append_node(deviceNode);
  //   for (auto& [spkey, spvalue] : devalue.spotProxys) {
  //     auto spInfo = spvalue.spotData.spotMessage;
  //     auto spNode = xmlDoc.allocate_node(rapidxml::node_element, "Signal", nullptr);
  //     for (auto& [spAttrName, spAttrIndex] : m_resourceIndex.GetSpotStoredIndexs()) {
  //       if (spAttrName == "SignalType" || spAttrName == "AlarmMeaning" || spAttrName == "NormalMeaning" ||
  //           spAttrName == "MapperValue")
  //         continue;
  //       spNode->append_attribute(
  //           xmlDoc.allocate_attribute(spAttrName.c_str(), xmlDoc.allocate_string(spInfo[spAttrIndex].c_str())));
  //     }
  //     spNode->append_attribute(xmlDoc.allocate_attribute("SPID", xmlDoc.allocate_string(spkey.c_str())));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("NormalMeaning", xmlDoc.allocate_string("bbb")));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("OptionID", xmlDoc.allocate_string("ccc")));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("Unit", xmlDoc.allocate_string("ddd")));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("SPID", xmlDoc.allocate_string("eee")));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("SPName", xmlDoc.allocate_string(spkey.c_str())));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("SpNiceName", xmlDoc.allocate_string("hhh")));
  //     // spNode->append_attribute(xmlDoc.allocate_attribute("SPType", xmlDoc.allocate_string("ggg")));
  //     deviceNode->append_node(spNode);
  //   }
  // }
  // std::ofstream file(filePath);
  // file << xmlDoc;
  // file.close();
  return true;
}

//设备删除时,把相关测点置为删除
void ResourceMgr::OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) {
  for (int i = 0, size = resource_ids->resource_id_size(); i < size; ++i) {
    m_spotCache->OnDeviceDeleted(resource_ids->resource_id(i));
  }
}

void ResourceMgr::OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) {}

void ResourceMgr::OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) {}

}  // namespace xboard
}  // namespace xbrother