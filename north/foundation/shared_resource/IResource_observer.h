#pragma once
#include <nlohmann/json.hpp>
#include <string>
namespace xbrother {
namespace xboard {
class SharedResourceManager;
class IResourceObserver {
  friend class SharedResourceManager;

 protected:
  virtual void OnUpdate(const nlohmann::json& resource,
                        const std::string& flag) = 0;
};
}  // namespace xboard
}  // namespace xbrother
