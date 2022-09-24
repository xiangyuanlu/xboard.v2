#pragma once
#include <string>
namespace xbrother {
namespace xboard {
class SharedResourceManager;
class IResourceObserver {
  friend class SharedResourceManager;

 protected:
  virtual void onUpdate(const std::string& str) = 0;
};
}  // namespace xboard
}  // namespace xbrother
