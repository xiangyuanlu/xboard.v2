
//管理设备和测点资源
//设备资源存一个数组，测点资源存信息数组和值指针
#pragma once
#include "ID_accessor.h"
#include "pkg/shared_resource/shr_center.h"
#include "resource_context.h"
#include "resource_handler.h"
#include "source_index.h"
#include "spot_cache.h"

namespace xbrother {
namespace xboard {

//资源管理，注意只能使用shared_ptr实例化
class ResourceMgr : public resource::IResourceSubscriber, public std::enable_shared_from_this<ResourceMgr> {
 public:
  virtual ~ResourceMgr();

  bool Init(const std::string& indexFilePath, SpotCache* spotCache);

  void Release(const std::string& path);

  bool LoadCSVResource(const std::string& path);

  bool CheckCSVResource(const std::string& path, std::string& errorMsg);

  inline SourceIndex& GetSourceIndex() { return m_sourceIndex; }

 public:
  void RegisterClearNotic(const std::string& name, ClearCallback callback);
  void RegisterParseNotic(const std::string& name, ParseCallback callback);
  void RegisterFinishNotice(const std::string& name, FinishCallback callback);
  void Degister(const std::string& name, int unusedType = ContextNoticeType::All);

  void SetRow(const std::string& id, const StdConfigOption& data) {
    m_resourceContext.SetRowData(id, data, m_sourceIndex.indexs);
  }

  void SaveFile() { m_resourceContext.Save2File(); }

  bool GetSUConfigInstance(const std::string& filePath, const std::string& GUID);

 protected:
  // 通常情况下，只关注删除设备事件

  virtual void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids);
  virtual void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources);
  virtual void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs);

 protected:
  ResourceContext m_resourceContext;  //资源上下文(点表
  SourceIndex m_sourceIndex;          //资源索引

  SpotCache* m_spotCache;                    //测点值缓存
  std::shared_ptr<IDAccessor> m_IDAccessor;  // ID编码器
};

}  // namespace xboard
}  // namespace xbrother