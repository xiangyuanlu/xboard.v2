#pragma once
#include <string>
#include <unordered_map>

#include "internal/app/event/plugin_manager.h"
#include "internal/app/event/processor.h"

namespace xbrother {
namespace xboard {
class IProcessor;

class CompressPluginManager : public IPluginManager {
 public:
  CompressPluginManager();

  ~CompressPluginManager();

  //初始化压缩插件管理器
  int Init() override;

  int CreateInstance(std::string name) override;

  int GetFilerByName(const std::string &compressName,
                     std::shared_ptr<IProcessor> &compress);

 private:
  // std::unordered_map<std::string, IProcessor> compressMap;
};
}  // namespace xboard
}  // namespace xbrother
