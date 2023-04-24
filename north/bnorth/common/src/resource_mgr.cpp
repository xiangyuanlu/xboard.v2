#include "resource_mgr.h"

namespace xbrother {
namespace xboard {

using namespace std;

shared_ptr<ResourceMgr> ResourceMgr::m_resourceMgr = make_shared<ResourceMgr>();

ResourceMgr::ResourceMgr() {}
ResourceMgr::~ResourceMgr() {}

bool ResourceMgr::Init() {}
void ResourceMgr::Update() {}

bool ResourceMgr::GetDevices(
    const std::string& thirdID,
    std::unordered_map<std::string, DeviceGroup>::iterator& deviceGroupIt) {}

bool ResourceMgr::GetDevice(
    const std::string& thirdID, const std::string& thirdIndex,
    std::unordered_map<std::string, std::shared_ptr<DeviceNode>>::iterator&
        deviceIt) {}

std::string ResourceMgr::GetWriteRID(const std::string& thirdID,
                                     std::string& thirdIndex) {}

void ResourceMgr::UpdateValue(const shared_ptr<SpotValue>& boardInfo,
                              const shared_ptr<vector<SpotValue>>& spotValues) {
}

void ResourceMgr::OnDevicesDeleted(
    const shared_ptr<ResourceIDs>& resource_ids) {}

void ResourceMgr::OnDevicesUpdate(const shared_ptr<nlohmann::json>& resources) {
}

void ResourceMgr::OnTemplatesUpdate(
    const shared_ptr<TemplateIDs>& templateIDs) {}

bool ResourceMgr::ParseResource(const nlohmann::json& resJson) { return true; }
}  // namespace xboard
}  // namespace xbrother