
/*管理资源映射关系和更新
我方资源系统-运营商资源系统
设备resource_id-device_id
——测点id-id
*/
#pragma once
#include "pkg/shared_resource/shr_center.h"
#include "src/b_define.h"

namespace xbrother {
namespace xboard {

class ResourceMgr : public resource::IResourceSubscriber {
 public:
  //单例，方便各模块调度
  static std::shared_ptr<ResourceMgr> GetInstance();

  ResourceMgr(const ResourceMgr&) = delete;
  ResourceMgr& operator=(const ResourceMgr&) = delete;
  ~ResourceMgr();

 public:
  bool Init();
  void Update();

  DeviceGroup GetDevices(const std::string& thirdType);

  std::shared_ptr<DeviceNode> GetDevice(const std::string& thirdDid);

  std::string GetWriteRID(const std::string& thirdDid, const std::string& thirdSpid);

  void UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues);

 protected:
  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids) final;
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources) final;
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs) final;

 private:
  ResourceMgr();
  bool ParseResource(const nlohmann::json& resJson);

 private:
  static std::shared_ptr<ResourceMgr> m_resourceMgr;
  //第三方设备ID-设备
  DeviceMap m_thirdDid2device;
  //设备resource_id-设备
  DeviceMap m_resourceID2device;
  std::shared_mutex m_deviceMtx;  //设备资源锁
};

}  // namespace xboard
}  // namespace xbrother