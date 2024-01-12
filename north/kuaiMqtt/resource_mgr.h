#include <iostream>

#include "pkg/shared_resource/shr_center.h"
namespace xbrother {
class ResourceMgr : public resource::IResourceSubscriber {
 private:
  /* data */
 public:
  ResourceMgr();
  ~ResourceMgr();

  void OnDevicesDeleted(const std::shared_ptr<ResourceIDs>& resource_ids);
  void OnDevicesUpdate(const std::shared_ptr<nlohmann::json>& resources);
  void OnTemplatesUpdate(const std::shared_ptr<TemplateIDs>& templateIDs);
};

}  // namespace xbrother