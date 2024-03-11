#include <iostream>
#include <mutex>
#include <unordered_map>

#include "file_mgr.h"
#include "kuaiMqtt_def/kuaiMqtt_conf.h"
#include "pkg/shared_resource/shr_center.h"
namespace xbrother {
namespace xboard {
class ResourceMgr : public resource::IResourceSubscriber {
 public:
  ResourceMgr();
  ~ResourceMgr();

  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids);
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources);
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs);

  bool ParseResource(const nlohmann::json& resJson);
  std::vector<std::string> GetRIDFromResource(const nlohmann::json& resJson);

 private:
  std::mutex resourceMutex;                                                                       //配置资源锁
  std::mutex resourceFileMutex;                                                                   //配置文件访问锁
  std::string resourceFilePath;                                                                   //配置表路径
  std::unordered_map<std::string, std::shared_ptr<ThirdSpotValue>> ridThirdSpot;                  //维护更新的测点表
  std::unordered_map<std::string, std::vector<std::shared_ptr<ThirdSpotValue>>> devRidThirdSpot;  //设备ID及其对应第三方测点
  std::unordered_map<std::string, std::shared_ptr<ThirdDevice>> ridThirdDevice;                   //设备表
};

}  // namespace xboard
}  // namespace xbrother