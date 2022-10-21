#pragma once
#include <string>
namespace xbrother {
namespace xboard {
class SharedResourceManager;
class IResourceObserver {
  friend class SharedResourceManager;

 protected:
  virtual void OnUpdate(const std::string& str, const std::string& flag) = 0;
};
}  // namespace xboard
}  // namespace xbrother
