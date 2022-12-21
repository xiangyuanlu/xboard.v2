#pragma once
#include <nlohmann/json.hpp>
#include <string>
namespace xbrother {
namespace xboard {
class SharedResourceManager;
class IResourceObserver {
  friend class SharedResourceManager;

 protected:
  //当资源过期时收到通知，不应该立即作出反应，应等待更新
  virtual void OnOverDue() = 0;
  //当资源更新时收到通知
  virtual void OnUpdate(const nlohmann::json& resource,
                        const std::string& flag) = 0;
};
}  // namespace xboard
}  // namespace xbrother
