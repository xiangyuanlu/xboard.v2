#pragma once
#include <string>
#include <unordered_map>

#include "internal/app/event/plugin_manager.h"
#include "internal/app/event/processor.h"
class IProcessor;
namespace xbrother {
namespace xboard {

class FilterPluginManager : public IPluginManager {
 public:
  FilterPluginManager();

  ~FilterPluginManager();

  //初始化过滤器插件管理器
  int Init() override;

  int CreateInstance(std::string name) override;

  int GetFilerByName(const std::string &filterName,
                     std::shared_ptr<IProcessor> &filter);

  // private:
  //  std::unordered_map<std::string, IProcessor *> m_filters;
};

}  // namespace xboard
}  // namespace xbrother
