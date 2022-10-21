#pragma once
#include <string>
#include <unordered_map>

#include "internal/app/event/plugin_manager.h"
#include "internal/app/event/processor.h"

namespace xbrother {
namespace xboard {

class IProcessor;

class EventGenPluginManager : public IPluginManager {
 public:
  EventGenPluginManager() {}

  ~EventGenPluginManager() {}

  //初始化过滤器插件管理器
  int Init() override;

  int CreateInstance(std::string name) override;

  int GetEventGenByName(const std::string &eventGenName,
                        std::shared_ptr<IProcessor> &eventGen);

 private:
  // std::unordered_map<std::string, IProcessor *> eventGenMap;
};

}  // namespace xboard
}  // namespace xbrother
