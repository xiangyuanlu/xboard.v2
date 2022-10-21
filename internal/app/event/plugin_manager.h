#pragma once
#include <shared_mutex>
#include <string>

namespace xbrother {
namespace xboard {

class IPluginManager {
 public:
  IPluginManager() {}

  virtual ~IPluginManager() {}

  virtual int Init() = 0;
  virtual int CreateInstance(std::string name) = 0;
};

}  // namespace xboard
}  // namespace xbrother
