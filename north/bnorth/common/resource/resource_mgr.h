
//管理设备和测点资源
//设备资源存一个数组，测点资源存信息数组和值指针
#pragma once
#include "pkg/shared_resource/shr_center.h"
#include "resource_container.h"
#include "resource_context.h"
#include "resource_index.h"
#include "spot_cache.h"

namespace xbrother {
namespace xboard {

class ResourceMgr : public resource::IResourceSubscriber {
 public:
  //单例，方便各模块调度
  static std::shared_ptr<ResourceMgr> GetInstance() {
    static std::shared_ptr<ResourceMgr> instance = std::make_shared<ResourceMgr>();
    return instance;
  }

  ResourceMgr(const ResourceMgr&) = delete;
  ResourceMgr& operator=(const ResourceMgr&) = delete;
  ResourceMgr();
  ~ResourceMgr();

 public:
  bool Init(const std::string& indexFilePath);

  void Update();

  bool LoadCSVResource(const std::string& path);

  bool CheckCSVResource(const std::string& path, std::string& errorMsg);

  inline const ResourceIndex& GetResourceIndex() { return m_resourceIndex; }
  std::shared_ptr<SpotCache> GetSpotCache() { return m_spotCache; }

 public:
  bool GetSpot(const std::string& thirdDid, const std::string& spid, ISpotContainer& spotContainer);
  bool GetSpots(const std::string& thirdDid, ISpotsContainer& spotsContainer);
  bool GetSpots(const std::string& thirdDid, const std::vector<std::string>& assignSpids,
                ISpotsContainer& spotsContainer);

  bool GetAllResource(IAllResourceContainer& allResContainer);

  bool GetDevice(const std::string& thirdDid, IDeviceContainer& deviceContainer);

  void Clear();

  void RegisterClearNotic(const std::string& name, ClearCallback callback);
  void RegisterParseNotic(const std::string& name, ParseCallback callback);
  void RegisterFinishNotice(const std::string& name, FinishCallback callback);

  void Degister(const std::string& name, int unusedType = ContextNoticeType::All);

  void SetRow(const std::string& id, const StdConfigOption& data) {
    m_resourceContext.SetRowData(id, data, m_resourceIndex.GetSourceIndexs());
  }

  void SaveFile() { m_resourceContext.Save2File(); }

  bool GetSUConfigInstance(const std::string& filePath,const std::string &GUID);

 protected:
  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) final;
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) final;
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) final;

 private:
  void InitResourceIndex();

  bool ParseResource(const DeviceProxy<std::vector<std::string>>& deviceSpots);

 private:
  //设备和测点信息
  std::unordered_map<std::string, DeviceProxy<SpotResource, DeviceResource>> m_thirdDid2device;

  std::shared_ptr<SpotCache> m_spotCache;  //测点值缓存
  ResourceContext m_resourceContext;       //资源上下文(点表
  ResourceIndex m_resourceIndex;           //资源索引

  std::unordered_map<int, int> m_device2sourceIndex;  //设备访问索引对应表格中的索引
  std::unordered_map<int, int> m_spot2sourceIndex;    //测点访问索引对应表格中的索引

  std::shared_mutex m_resMtx;  //资源锁
};

}  // namespace xboard
}  // namespace xbrother