
/*管理资源映射关系和更新
我方资源系统-运营商资源系统
设备resource_id-device_id
——测点id-id
*/
#pragma once
#include "b_define.h"
#include "pkg/shared_resource/shr_center.h"

namespace xbrother {
namespace xboard {

class ResourceMgr : public resource::IResourceSubscriber {
 public:
  //单例，方便各模块调度
  static std::shared_ptr<ResourceMgr>& GetInstance() { return m_resourceMgr; }
  ResourceMgr(const ResourceMgr&) = delete;
  ResourceMgr& operator=(const ResourceMgr&) = delete;
  ~ResourceMgr();

 public:
  bool Init();
  void Update();

  bool GetDevices(
      const std::string& thirdID,
      std::unordered_map<std::string, DeviceGroup>::iterator& deviceGroupIt);

  bool GetDevice(
      const std::string& thirdID, const std::string& thirdIndex,
      std::unordered_map<std::string, std::shared_ptr<DeviceNode>>::iterator&
          deviceIt);

  std::string GetWriteRID(const std::string& thirdID, std::string& thirdIndex);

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
  //第三方设备(类型)ID-该类设备map
  //如果第三方设备编码系统不使用设备类型区分，m_thirdID2devices是只含有一个DeviceGroup的map
  std::unordered_map<std::string, DeviceGroup> m_thirdID2devices;
  //我方resource_id-设备
  std::unordered_map<std::string, std::shared_ptr<DeviceNode>> m_rid2device;
  std::shared_mutex m_deviceMtx;  //设备资源锁
};

}  // namespace xboard
}  // namespace xbrother