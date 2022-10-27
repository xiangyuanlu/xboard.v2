#include "internal/app/event/fliter_plugin_manager.h"

#include "internal/app/event/fliter_plugin.h"
#include "internal/app/event/register.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

FilterPluginManager::FilterPluginManager() {}

FilterPluginManager::~FilterPluginManager() {}

int FilterPluginManager::Init() { return SUCCESS_X; }

int FilterPluginManager::CreateInstance(std::string name) {
  // ProcessorRegister<IProcessor, FilterPlugin> filter(name);
  //  IProcessor *proc =
  // ProcessorFactory<IProcessor>::Instance().GetProcessor(name);
  return SUCCESS_X;
}

int FilterPluginManager::GetFilerByName(const std::string &filterName,
                                        std::shared_ptr<IProcessor> &filter) {
  // IProcessor *proc =
  // ProcessorFactory<IProcessor>::Instance().GetProcessor(filterName);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
