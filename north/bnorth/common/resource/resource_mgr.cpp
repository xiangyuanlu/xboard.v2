#include "resource_mgr.h"

#include <unistd.h>

#include "pkg/util/log/log.h"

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
  m_resourceContext.Release();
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

//将资源信息保存到文件
void ResourceMgr::SaveFile() { m_resourceContext.SaveFile(); }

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

}  // namespace xboard
}  // namespace xbrother