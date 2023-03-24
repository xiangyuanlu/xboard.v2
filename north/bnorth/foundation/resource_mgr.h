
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
  static ResourceMgr& GetInstance() {
    static ResourceMgr instance;
    return instance;
  }
  ResourceMgr(const ResourceMgr&) = delete;
  ResourceMgr& operator=(const ResourceMgr&) = delete;
  ~ResourceMgr();

 public:
  bool Init();
  void Update();

  const std::shared_ptr<DeviceNode>& GetDevice(const std::string& did);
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
  //第三方设备ID-设备
  std::unordered_map<std::string, std::shared_ptr<DeviceNode>> m_did2device;
  //我方resource_id-设备
  std::unordered_map<std::string, std::shared_ptr<DeviceNode>> m_rid2device;
  std::shared_mutex m_deviceMtx;  //设备资源锁
};

}  // namespace xboard
}  // namespace xbrother