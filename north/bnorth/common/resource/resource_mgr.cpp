#include "resource_mgr.h"

namespace xbrother {
namespace xboard {

using namespace std;

shared_ptr<ResourceMgr> ResourceMgr::m_resourceMgr = nullptr;

// std::shared_ptr<ResourceMgr> ResourceMgr::GetInstance() {
//   if (!m_resourceMgr) m_resourceMgr = make_shared<ResourceMgr>();
//   return m_resourceMgr;
// }

ResourceMgr::ResourceMgr() {}

ResourceMgr::~ResourceMgr() {}

bool ResourceMgr::Init() {}

void ResourceMgr::Update() {}

DeviceGroup ResourceMgr::GetDevices(const std::string& thirdType) {}

std::shared_ptr<DeviceNode> ResourceMgr::GetDevice(const std::string& thirdDid) {}

std::string ResourceMgr::GetWriteRID(const std::string& thirdDid, const std::string& thirdSpid) {}

void ResourceMgr::UpdateValue(const shared_ptr<SpotValue>& boardInfo, const shared_ptr<vector<SpotValue>>& spotValues) {
}

void ResourceMgr::OnDevicesDeleted(const shared_ptr<ResourceIDs>& resource_ids) {}

void ResourceMgr::OnDevicesUpdate(const shared_ptr<nlohmann::json>& resources) {}

void ResourceMgr::OnTemplatesUpdate(const shared_ptr<TemplateIDs>& templateIDs) {}

bool ResourceMgr::ParseResource(const nlohmann::json& resJson) { return true; }

}  // namespace xboard
}  // namespace xbrother