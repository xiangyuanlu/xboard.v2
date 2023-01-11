#include "resource_publisher.h"

#include "shr_center.h"

namespace xbrother {
namespace resource {

void ResourcePublisher::PublishEvent(SHREvent& event) {
  SHRCenter::GetInstance().AddSHREvent(event);
}

void ResourcePublisher::PublishEvent(ResourceIDs& resource_ids) {
  SHREvent deleteEvent(SHREventType::Delete,
                       std::make_shared<ResourceIDs>(std::move(resource_ids)));
  SHRCenter::GetInstance().AddSHREvent(deleteEvent);
}

void ResourcePublisher::PublishEvent(nlohmann::json& resources) {
  SHREvent updateEvent(SHREventType::Update,
                       std::make_shared<nlohmann::json>(std::move(resources)));
  SHRCenter::GetInstance().AddSHREvent(updateEvent);
}

void ResourcePublisher::PublishEvent(TemplateIDs& templateIDs) {
  SHREvent templateEvent(SHREventType::Template,
                         std::make_shared<TemplateIDs>(std::move(templateIDs)));
  SHRCenter::GetInstance().AddSHREvent(templateEvent);
}

}  // namespace resource
}  // namespace xbrother