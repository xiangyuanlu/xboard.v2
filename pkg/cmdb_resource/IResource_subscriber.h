//资源订阅者，资源更新时收到相应通知消息,需要提供一个与该订阅者生命周期相同的shared_ptr
#pragma once
#include <nlohmann/json.hpp>
#include <string>

#include "internal/pkg/proto/common/common.pb.h"
using internal::pkg::proto::common::ResourceIDs;
using internal::pkg::proto::common::TemplateIDs;

namespace xbrother {
namespace resource {
class SHRCenter;
class IResourceSubscriber {
  friend class SHRCenter;

 protected:
  //当设备删除时收到通知
  // virtual void OnDevicesDeleted(const ResourceIDs& resource_ids) = 0;
  // //当设备更新时收到通知，包含直接增删改设备和修改点表
  // virtual void OnDevicesUpdate(const nlohmann::json& resources) = 0;
  // //当点表更新时发布通知
  // virtual void OnTemplatesUpdate(const TemplateIDs& templateIDs) = 0;
  virtual void OnDevicesDeleted(
      const std::shared_ptr<ResourceIDs>& resource_ids) = 0;
  virtual void OnDevicesUpdate(
      const std::shared_ptr<nlohmann::json>& resources) = 0;
  virtual void OnTemplatesUpdate(
      const std::shared_ptr<TemplateIDs>& templateIDs) = 0;
};
}  // namespace resource
}  // namespace xbrother
