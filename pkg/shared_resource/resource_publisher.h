//（伪）资源发布者，当资源更新时通知资源中心作出相应动作
#pragma once
#include <nlohmann/json.hpp>
#include <string>

#include "internal/pkg/proto/common/common.pb.h"
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::TemplateIDs;

namespace xbrother {
namespace resource {

struct SHREvent;

// PS 在所有前置处理完成之后发布事件
class ResourcePublisher {
 public:
  //发布自定义类型的事件
  void PublishEvent(SHREvent& event);
  //当设备删除时发布通知
  void PublishEvent(ResourceIDs& resource_ids);
  //当设备更新时发布通知
  void PublishEvent(nlohmann::json& resources);
  //当点表更新时发布通知
  void PublishEvent(TemplateIDs& templateIDs);
};
}  // namespace resource
}  // namespace xbrother